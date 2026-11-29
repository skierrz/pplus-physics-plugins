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
// drops, exact 5-frame Stack 9 pickup window, and zero ECB/ActionMain side
// effects on ledgedashes or wavelands.
//
// Verified against Stock P+ 3.2.1 mem1.bin:
//   - soModuleEnumeration::m_controllerModule = +0x5C
//   - soModuleEnumeration::m_workManageModule = +0x64
//   - soModuleEnumeration::m_itemManageModule = +0xA8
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
// ============================================================================

namespace {

static const int MODULE_SORA_MELEE = 27;

static const u32 ADDR_CHANGE_STATUS_PRE_INIT = 0x8077FDCC; // lwz r23, 52(r29)
static const u32 ADDR_STATUS_FIXPOS_CHANGED  = 0x80780248; // lbz r0, 124(r30)

static const u32 ST_ESCAPE_AIR  = 0x21;
static const u32 SIT_AIR        = 2;
static const u32 WORK_LA_BIT_4  = 0x12000004; // Air-dodge item pickup latched bit
static const u32 WORK_RA_BASIC0 = 0x20000000; // EscapeAir Stack 9 counter

inline u8* ptrAt(void* base, u32 offset) {
    return *reinterpret_cast<u8**>(static_cast<u8*>(base) + offset);
}

inline void* vfunc(void* obj, u32 vtablePtrOff, u32 slotOff) {
    u8* vt = *reinterpret_cast<u8**>(static_cast<u8*>(obj) + vtablePtrOff);
    return *reinterpret_cast<void**>(vt + slotOff);
}

inline u8* getModuleEnum(void* acc) { return ptrAt(acc, 0xD8); }
inline u8* modSituation(void* acc)  { return ptrAt(getModuleEnum(acc), 0x14); }
inline u8* modStop(void* acc)       { return ptrAt(getModuleEnum(acc), 0x44); }
inline u8* modController(void* acc) { return ptrAt(getModuleEnum(acc), 0x5C); }
inline u8* modWork(void* acc)       { return ptrAt(getModuleEnum(acc), 0x64); }
inline u8* modItemManage(void* acc) { return ptrAt(getModuleEnum(acc), 0xA8); }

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
    if (itemManagePickupItem(itemMod, 0, 0xFFFFFFFFu, 1, 0) != 0) {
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

static Syringe::PluginMeta s_meta = {
    "PPlusItemGrabFix",
    "skier",
    { 1, 1, 0 },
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
    if (api) {
        api->sySimpleHookRel(ADDR_CHANGE_STATUS_PRE_INIT, reinterpret_cast<const void*>(hookChangeStatusPreInit), MODULE_SORA_MELEE);
        api->sySimpleHookRel(ADDR_STATUS_FIXPOS_CHANGED,  reinterpret_cast<const void*>(hookStatusFixPosChanged), MODULE_SORA_MELEE);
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
