#include <OS/OSError.h>
#include <types.h>
#include "syringe_v060.hpp"

// ============================================================================
// Standalone Patch A: PPlusItemGrabFix.rel (rel_id 0x5021)
// Target: Stock Project+ 3.2.1 (ZERO RSBE01.GCT edits required)
// Composable with PPlusWavelandFix.rel (100% disjoint hook addresses)
//
// Restores legacy pre-3.2 "item grab before air-dodge" (P_prev) across all
// 360 degrees (rising and descending, forward/upward/backward/downward) while
// also preserving clean post-displacement (P_0) pickup with zero same-frame
// drops, exact 5-frame Stack 9 pickup window, accurate post-movement pickup
// flash VFX placement at HaveN, and zero ECB/ActionMain side effects on
// ledgedashes or wavelands.
//
// Verified against Stock P+ 3.2.1 mem1.bin:
//   - soModuleEnumeration::m_modelModule      = +0x04
//   - soModuleEnumeration::m_controllerModule = +0x5C
//   - soModuleEnumeration::m_workManageModule = +0x64
//   - soModuleEnumeration::m_effectModule     = +0x88
//   - soModuleEnumeration::m_itemManageModule = +0xA8
//   - soModelModuleImpl::setUpMtxFinal()      = vtable(+0x08) +0x1C (0x8071434C)
//   - soModelModuleImpl::clearSetUpMtx()      = vtable(+0x08) +0x24 (0x80714810)
//   - soEffectModuleImpl::req(EfID, int, ...) = vtable(+0x00) +0x28 (0x807A32CC)
//   - soItemManageModuleImpl::pickupItem(u8, u32, u32, u32) = vtable +0x38 (0x807C30E8)
//     (exact dispatch of EscapeAir Stack 9 PSA 1F000400 at 0x80FADA4C: 0, -1, 1, 0)
//   - soItemManageModuleImpl::isHaveItem(u32) = vtable +0x40 (0x807C2E08)
//   - soWorkManageModuleImpl::getInt(u32)     = vtable +0x18 (0x807AC9E0)
//   - soWorkManageModuleImpl::isFlag(u32)     = vtable +0x4C (0x807ACCDC)
//   - soWorkManageModuleImpl::onFlag(u32)     = vtable +0x50 (0x807ACD10)
//   - soControllerModuleImpl::resetTrigger()  = vtable +0x18 (exact 07020000 at 0x80763488)
//   - Hook 1 (0x8077FDCC, pre-initStatus): direct pickupItem at P_prev before
//     EscapeAir::initStatus ($80884FD8) displaces the fighter. Never runs
//     ActionMain/subactions early, so ECBs and ledgedash raycasts are untouched.
//   - Hook 2 (0x80780248, processFixPosition): direct pickupItem at P_0 on
//     Frame 0 (when composed with PPlusWavelandFix's pre-movement descending
//     pass). Never alters m_isChanged or triggers extra interpretCmd ticks.
//   - Hook 3 (0x80844F74, Fighter::notifyHaveItem): while inside Hooks 1/2,
//     defers the one-shot item-pickup glow VFX (effectID = 53) instead of
//     spawning it at the stale pre-displacement HaveN bone pose.
//   - Hook 4 (0x80710988, StageObject::processFixCamera): right at Brawl's own
//     setUpMtxFinal() (before effect.update), clears any stale bone cache,
//     computes final end-of-frame matrices, and emits effectID = 53 once at
//     the accurate post-movement HaveN hand position.
// ============================================================================

extern "C" void* g_igSuppressAcc  = 0;
extern "C" u8    g_igPendingCount = 0;

namespace {

static const int MODULE_SORA_MELEE = 27;

static const u32 ADDR_CHANGE_STATUS_PRE_INIT   = 0x8077FDCC; // lwz r23, 52(r29)
static const u32 ADDR_STATUS_FIXPOS_CHANGED    = 0x80780248; // lbz r0, 124(r30)
static const u32 ADDR_NOTIFY_HAVE_ITEM_VFX     = 0x80844F74; // lwz r3, 216(r30)
static const u32 ADDR_FIX_CAMERA_PRE_SETUP_MTX = 0x80710988; // lwz r3, 216(r31)

static const u32 ST_ESCAPE_AIR  = 0x21;
static const u32 SIT_AIR        = 2;
static const u32 WORK_LA_BIT_4  = 0x12000004; // Air-dodge item pickup latched bit
static const u32 WORK_RA_BASIC0 = 0x20000000; // EscapeAir Stack 9 counter
static const u32 EFFECT_ITEM_PICKUP_GLOW = 53;

static const int MAX_PENDING_VFX = 8;

struct Vec3f {
    float x;
    float y;
    float z;
};

struct PendingPickupVfx {
    void* acc;
    u32   nodeId;
};

static PendingPickupVfx s_pendingVfx[MAX_PENDING_VFX];

inline u8* ptrAt(void* base, u32 offset) {
    return *reinterpret_cast<u8**>(static_cast<u8*>(base) + offset);
}

inline void* vfunc(void* obj, u32 vtablePtrOff, u32 slotOff) {
    u8* vt = *reinterpret_cast<u8**>(static_cast<u8*>(obj) + vtablePtrOff);
    return *reinterpret_cast<void**>(vt + slotOff);
}

inline u8* getModuleEnum(void* acc) { return ptrAt(acc, 0xD8); }
inline u8* modModel(void* acc)      { return ptrAt(getModuleEnum(acc), 0x04); }
inline u8* modSituation(void* acc)  { return ptrAt(getModuleEnum(acc), 0x14); }
inline u8* modStop(void* acc)       { return ptrAt(getModuleEnum(acc), 0x44); }
inline u8* modController(void* acc) { return ptrAt(getModuleEnum(acc), 0x5C); }
inline u8* modWork(void* acc)       { return ptrAt(getModuleEnum(acc), 0x64); }
inline u8* modEffect(void* acc)     { return ptrAt(getModuleEnum(acc), 0x88); }
inline u8* modItemManage(void* acc) { return ptrAt(getModuleEnum(acc), 0xA8); }

inline void modelSetUpMtxFinal(void* modelMod) {
    // Verified in mem1.bin @ 0x80710994 (vtable +0x1C -> 0x8071434C)
    typedef void (*SetUpFinalFn)(void*);
    reinterpret_cast<SetUpFinalFn>(vfunc(modelMod, 0x08, 0x1C))(modelMod);
}

inline void modelClearSetUpMtx(void* modelMod) {
    // Verified in mem1.bin @ 0x807132C4 (vtable +0x24 -> 0x80714810)
    typedef void (*ClearFn)(void*);
    reinterpret_cast<ClearFn>(vfunc(modelMod, 0x08, 0x24))(modelMod);
}

inline u32 effectReqNode(void* effectMod, u32 efId, u32 nodeId,
                         const Vec3f* pos, const Vec3f* rot, float scale,
                         const Vec3f* posRnd, const Vec3f* rotRnd,
                         u32 isFollowRot, u32 arg9) {
    // Exact mirror of Fighter::notifyHaveItem @ 0x80844F10..0x80844F88
    // (soEffectModuleImpl::req vtable +0x28 -> 0x807A32CC)
    typedef u32 (*ReqFn)(void*, u32, u32, const Vec3f*, const Vec3f*, float,
                         const Vec3f*, const Vec3f*, u32, u32);
    return reinterpret_cast<ReqFn>(vfunc(effectMod, 0x00, 0x28))(
        effectMod, efId, nodeId, pos, rot, scale, posRnd, rotRnd, isFollowRot, arg9);
}

inline int stageObjectGetKind(void* stageObj) {
    typedef int (*GetKindFn)(void*);
    return reinterpret_cast<GetKindFn>(vfunc(stageObj, 0x3C, 0xA4))(stageObj);
}

inline u32 statusGetKind(void* statusMod) {
    return *reinterpret_cast<u32*>(static_cast<u8*>(statusMod) + 0x34);
}

inline u32 situationGetKind(void* sitMod) {
    return *reinterpret_cast<u32*>(static_cast<u8*>(sitMod) + 0x2C);
}

inline int stopIsStop(void* stopMod) {
    typedef int (*StopFn)(void*);
    return reinterpret_cast<StopFn>(vfunc(stopMod, 0x00, 0x2C))(stopMod);
}

inline int itemManagePickupItem(void* itemMod, u8 arg0, u32 arg2, u32 arg3, u32 arg1) {
    // Verified in mem1.bin @ 0x80AF64A8 -> 0x807C30E8 (pickupItem)
    typedef int (*PickupFn)(void*, u8, u32, u32, u32);
    return reinterpret_cast<PickupFn>(vfunc(itemMod, 0x00, 0x38))(itemMod, arg0, arg2, arg3, arg1);
}

inline int itemManageIsHaveItem(void* itemMod, u32 index) {
    // Verified in mem1.bin @ 0x80AF64B0 -> 0x807C2E08 (isHaveItem)
    typedef int (*HaveFn)(void*, u32);
    return reinterpret_cast<HaveFn>(vfunc(itemMod, 0x00, 0x40))(itemMod, index);
}

inline int workGetInt(void* workMod, u32 id) {
    // Verified in mem1.bin @ 0x80AF43C4 -> 0x807AC9E0 (getInt)
    typedef int (*GetIntFn)(void*, u32);
    return reinterpret_cast<GetIntFn>(vfunc(workMod, 0x00, 0x18))(workMod, id);
}

inline int workIsFlag(void* workMod, u32 id) {
    // Verified in mem1.bin @ 0x80AF43F8 -> 0x807ACCDC (isFlag)
    typedef int (*IsFlagFn)(void*, u32);
    return reinterpret_cast<IsFlagFn>(vfunc(workMod, 0x00, 0x4C))(workMod, id);
}

inline void workOnFlag(void* workMod, u32 id) {
    // Verified in mem1.bin @ 0x80AF43FC -> 0x807ACD10 (onFlag)
    typedef void (*OnFlagFn)(void*, u32);
    reinterpret_cast<OnFlagFn>(vfunc(workMod, 0x00, 0x50))(workMod, id);
}

inline void controllerResetTrigger(void* ctrlMod) {
    // Verified in mem1.bin @ 0x80763490 (PSA 07020000 -> vtable +0x18)
    typedef void (*ResetTrigFn)(void*);
    reinterpret_cast<ResetTrigFn>(vfunc(ctrlMod, 0x00, 0x18))(ctrlMod);
}

inline bool isEligibleAirDodgeFighter(void* statusMod, void* acc) {
    void* stageObj = ptrAt(acc, 0x08);
    if (!stageObj || stageObjectGetKind(stageObj) != 0) return false;
    if (statusGetKind(statusMod) != ST_ESCAPE_AIR) return false;
    if (situationGetKind(modSituation(acc)) != SIT_AIR) return false;
    if (stopIsStop(modStop(acc)) != 0) return false;
    if (itemManageIsHaveItem(modItemManage(acc), 0) != 0) return false;
    return true;
}

inline void tryDirectAirDodgePickup(void* statusMod, void* acc, int expectedRaBasic0) {
    if (!isEligibleAirDodgeFighter(statusMod, acc)) return;

    u8* workMod = modWork(acc);
    if (workIsFlag(workMod, WORK_LA_BIT_4) != 0) return;
    if (workGetInt(workMod, WORK_RA_BASIC0) != expectedRaBasic0) return;

    u8* itemMod = modItemManage(acc);
    // Exact mirror of EscapeAir Stack 9 sub 0x80FADA44:
    //   1F000400 (0, 0, -1, 1) -> pickupItem(0, 0xFFFFFFFF, 1, 0)
    //   If (isHaveItem(0)) { LA-Bit[4] = 1; resetTrigger(); }
    // Defer the one-shot pickup glow (effectID = 53) until processFixCamera
    // so it spawns at the post-movement HaveN hand pose instead of stale P_prev.
    g_igSuppressAcc = acc;
    const int picked = itemManagePickupItem(itemMod, 0, 0xFFFFFFFFu, 1, 0);
    g_igSuppressAcc = 0;

    if (picked != 0) {
        if (itemManageIsHaveItem(itemMod, 0) != 0) {
            workOnFlag(workMod, WORK_LA_BIT_4);
            controllerResetTrigger(modController(acc));
        }
    }
}

} // anonymous namespace

extern "C" {

// 1. Pre-initStatus (0x8077FDCC): Check Area #7 pickup at P_prev before
//    EscapeAir::initStatus ($80884FD8) displaces the fighter to P_0.
//    Never invokes animCmdInterpret, leaving ActionMain/ECB/transitions intact.
void igOnPreInitStatus(void* statusMod, void* acc) {
    tryDirectAirDodgePickup(statusMod, acc, 0);
}

// 2. processFixPosition (0x80780248): Check Area #7 pickup at P_0 on Frame 0
//    after Process_Update moves and refreshes areas (needed when composed with
//    PPlusWavelandFix's descending pre-movement pass). Never modifies m_isChanged.
void igOnStatusFixPosChanged(void* statusMod, void* acc) {
    tryDirectAirDodgePickup(statusMod, acc, 1);
}

// 3. Fighter::notifyHaveItem (0x80844F74): Record deferred pickup glow VFX
//    (effectID = 53) and skip spawning it at the stale pre-movement HaveN pose.
void igQueueDeferredVfx(void* acc, u32 nodeId) {
    int emptySlot = -1;
    for (int i = 0; i < MAX_PENDING_VFX; ++i) {
        if (s_pendingVfx[i].acc == acc) {
            s_pendingVfx[i].nodeId = nodeId;
            return;
        }
        if (emptySlot < 0 && s_pendingVfx[i].acc == 0) {
            emptySlot = i;
        }
    }
    if (emptySlot >= 0) {
        s_pendingVfx[emptySlot].acc    = acc;
        s_pendingVfx[emptySlot].nodeId = nodeId;
        g_igPendingCount = static_cast<u8>(g_igPendingCount + 1);
    } else {
        s_pendingVfx[0].acc    = acc;
        s_pendingVfx[0].nodeId = nodeId;
    }
}

// 4. StageObject::processFixCamera (0x80710988): Before Brawl's setUpMtxFinal(),
//    if this fighter has a deferred pickup glow, clear any stale partial bone
//    cache, run setUpMtxFinal() once, and emit effectID = 53 at final HaveN.
u32 igOnFixCameraPreSetUpMtx(void* acc) {
    int slot = -1;
    for (int i = 0; i < MAX_PENDING_VFX; ++i) {
        if (s_pendingVfx[i].acc == acc) {
            slot = i;
            break;
        }
    }
    if (slot < 0) return 0;

    const u32 nodeId = s_pendingVfx[slot].nodeId;
    s_pendingVfx[slot].acc    = 0;
    s_pendingVfx[slot].nodeId = 0;
    if (g_igPendingCount > 0) {
        g_igPendingCount = static_cast<u8>(g_igPendingCount - 1);
    }

    u8* modelMod = modModel(acc);
    if (modelMod) {
        modelClearSetUpMtx(modelMod);
        modelSetUpMtxFinal(modelMod);
    }

    u8* effectMod = modEffect(acc);
    if (effectMod) {
        Vec3f zero = { 0.0f, 0.0f, 0.0f };
        effectReqNode(effectMod, EFFECT_ITEM_PICKUP_GLOW, nodeId,
                      &zero, &zero, 1.0f, &zero, &zero, 0, 0);
    }
    return 1;
}

// 0x8077FDCC: orig lwz r23, 52(r29); live r29 = statusMod, r31 = acc
asm void hookChangeStatusPreInit() {
    nofralloc
    lwz     r0, 52(r29)
    cmpwi   r0, 0x21
    bne+    ret_normal

    stwu    r1, -0x10(r1)
    mflr    r0
    stw     r0, 0x08(r1)
    mr      r3, r29
    mr      r4, r31
    bl      igOnPreInitStatus
    lwz     r0, 0x08(r1)
    mtlr    r0
    addi    r1, r1, 0x10

ret_normal:
    lwz     r23, 52(r29)
    lis     r12, 0x8077
    ori     r12, r12, 0xFDD0
    mtctr   r12
    bctr
}

// 0x80780248: orig lbz r0, 124(r30); live r30 = statusMod, r31 = acc
asm void hookStatusFixPosChanged() {
    nofralloc
    lbz     r0, 124(r30)
    cmpwi   r0, 0
    beq+    ret_normal

    lwz     r0, 52(r30)
    cmpwi   r0, 0x21
    bne+    ret_changed

    stwu    r1, -0x10(r1)
    mflr    r0
    stw     r0, 0x08(r1)
    mr      r3, r30
    mr      r4, r31
    bl      igOnStatusFixPosChanged
    lwz     r0, 0x08(r1)
    mtlr    r0
    addi    r1, r1, 0x10

ret_changed:
    lbz     r0, 124(r30)
ret_normal:
    lis     r12, 0x8078
    ori     r12, r12, 0x024C
    mtctr   r12
    bctr
}

// 0x80844F74: orig lwz r3, 216(r30); live r30 = acc, r25 = nodeId (HaveN)
// On the fast path (normal_vfx), preserves r4..r10 and f1 for effect.req.
asm void hookNotifyHaveItemVfx() {
    nofralloc
    lis     r12, g_igSuppressAcc@ha
    lwz     r12, g_igSuppressAcc@l(r12)
    cmplw   r12, r30
    bne+    normal_vfx

    stwu    r1, -0x10(r1)
    mflr    r0
    stw     r0, 0x08(r1)
    mr      r3, r30
    mr      r4, r25
    bl      igQueueDeferredVfx
    lwz     r0, 0x08(r1)
    mtlr    r0
    addi    r1, r1, 0x10

    lis     r12, 0x8084
    ori     r12, r12, 0x4F8C
    mtctr   r12
    bctr

normal_vfx:
    lwz     r3, 216(r30)
    lis     r12, 0x8084
    ori     r12, r12, 0x4F78
    mtctr   r12
    bctr
}

// 0x80710988: orig lwz r3, 216(r31); live r29 = StageObject*, r31 = acc
asm void hookFixCameraPreSetUpMtx() {
    nofralloc
    lis     r12, g_igPendingCount@ha
    lbz     r12, g_igPendingCount@l(r12)
    cmpwi   r12, 0
    beq+    ret_normal

    stwu    r1, -0x10(r1)
    mflr    r0
    stw     r0, 0x08(r1)
    mr      r3, r31
    bl      igOnFixCameraPreSetUpMtx
    lwz     r0, 0x08(r1)
    mtlr    r0
    addi    r1, r1, 0x10

    cmpwi   r3, 0
    bne-    ret_handled

ret_normal:
    lwz     r3, 216(r31)
    lis     r12, 0x8071
    ori     r12, r12, 0x098C
    mtctr   r12
    bctr

ret_handled:
    lis     r12, 0x8071
    ori     r12, r12, 0x09A0
    mtctr   r12
    bctr
}

static Syringe::PluginMeta s_meta = {
    "PPlusItemGrabFix",
    "skier",
    { 1, 2, 0 },
    { 0, 6, 0 }
};

typedef void (*PFN_voidfunc)();
__attribute__((section(".ctors"))) extern PFN_voidfunc _ctors[];
__attribute__((section(".dtors"))) extern PFN_voidfunc _dtors[];

Syringe::PluginMeta* _prolog(SyringeCore::CoreApi* api);
void _epilog();
void _unresolved();

Syringe::PluginMeta* _prolog(SyringeCore::CoreApi* api) {
    for (PFN_voidfunc* ctor = _ctors; *ctor; ++ctor) {
        (*ctor)();
    }
    g_igSuppressAcc  = 0;
    g_igPendingCount = 0;
    for (int i = 0; i < MAX_PENDING_VFX; ++i) {
        s_pendingVfx[i].acc    = 0;
        s_pendingVfx[i].nodeId = 0;
    }
    if (api) {
        api->sySimpleHookRel(ADDR_CHANGE_STATUS_PRE_INIT,   reinterpret_cast<const void*>(hookChangeStatusPreInit),  MODULE_SORA_MELEE);
        api->sySimpleHookRel(ADDR_STATUS_FIXPOS_CHANGED,    reinterpret_cast<const void*>(hookStatusFixPosChanged),  MODULE_SORA_MELEE);
        api->sySimpleHookRel(ADDR_NOTIFY_HAVE_ITEM_VFX,     reinterpret_cast<const void*>(hookNotifyHaveItemVfx),    MODULE_SORA_MELEE);
        api->sySimpleHookRel(ADDR_FIX_CAMERA_PRE_SETUP_MTX, reinterpret_cast<const void*>(hookFixCameraPreSetUpMtx), MODULE_SORA_MELEE);
        OSReport("[PPlusItemGrabFix] Registered standalone hooks on sora_melee (zero GCT edits)\n");
    }
    return &s_meta;
}

void _epilog() {
    for (PFN_voidfunc* dtor = _dtors; *dtor; ++dtor) {
        (*dtor)();
    }
}
void _unresolved() {}

} // extern "C"
