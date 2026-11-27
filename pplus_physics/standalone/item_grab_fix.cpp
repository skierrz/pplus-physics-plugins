#include <OS/OSError.h>
#include <types.h>
#include "syringe_v060.hpp"

// ============================================================================
// Standalone Plugin: PPlusItemGrabFix.rel (rel_id 0x5021)
// Target: Unmodified Stock Project+ 3.2.1 (ZERO RSBE01.GCT / NETPLAY.GCT edits)
// Composable with PPlusWavelandFix.rel (100% disjoint hook addresses)
//
// Restores legacy pre-3.2 "item grab before air-dodge" (P_prev) across all
// directions (rising and descending, forward/upward/backward/downward) while
// preserving clean post-displacement (P_0) pickup with zero same-frame drops
// and an exact 5-frame Stack 9 pickup window.
//
// Verified hook sites in Stock Project+ 3.2.1 sora_melee.rel (module ID 27):
//   - soModuleEnumeration::m_itemManageModule = +0xA8
//   - soItemManageModuleImpl::isHaveItem(u32) = vtable +0x40 (0x807C2E08)
//   - soStatusModuleImpl::changeStatus:
//       * 0x8077FDCC (lwz r23, 52(r29)): pre-initStatus (at P_prev)
//       * 0x8077FE2C (li r0, 0):         post-initStatus, pre-interpretCmd(0, mask=5)
//   - soStatusModuleImpl::processFixPosition:
//       * 0x80780248 (lbz r0, 124(r30)): P_0 check when composed with PPlusWavelandFix
// ============================================================================

namespace {

static const int MODULE_SORA_MELEE = 27;

static const u32 ADDR_CHANGE_STATUS_PRE_INIT   = 0x8077FDCC; // lwz r23, 52(r29)
static const u32 ADDR_CHANGE_STATUS_POST_INIT  = 0x8077FE2C; // li r0, 0
static const u32 ADDR_STATUS_FIXPOS_CHANGED    = 0x80780248; // lbz r0, 124(r30)

static const u32 ST_ESCAPE_AIR  = 0x21;
static const u32 SIT_AIR        = 2;
static const u32 WORK_LA_BIT_4  = 0x12000004; // Air-dodge item pickup latched bit
static const u32 WORK_RA_BASIC0 = 0x20000000; // EscapeAir Stack 9 counter

static void* s_preInitStatusMod = 0;

inline u8* ptrAt(void* base, u32 offset) {
    return *reinterpret_cast<u8**>(static_cast<u8*>(base) + offset);
}

inline void* vfunc(void* obj, u32 vtablePtrOff, u32 slotOff) {
    u8* vt = *reinterpret_cast<u8**>(static_cast<u8*>(obj) + vtablePtrOff);
    return *reinterpret_cast<void**>(vt + slotOff);
}

inline u8* getModuleEnum(void* acc) { return ptrAt(acc, 0xD8); }
inline u8* modPosture(void* acc)    { return ptrAt(getModuleEnum(acc), 0x0C); }
inline u8* modSituation(void* acc)  { return ptrAt(getModuleEnum(acc), 0x14); }
inline u8* modStop(void* acc)       { return ptrAt(getModuleEnum(acc), 0x44); }
inline u8* modWork(void* acc)       { return ptrAt(getModuleEnum(acc), 0x64); }
inline u8* modAnimCmd(void* acc)    { return ptrAt(getModuleEnum(acc), 0x6C); }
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

inline int itemManageIsHaveItem(void* itemMod, u32 index) {
    typedef int (*HaveFn)(void*, u32);
    return reinterpret_cast<HaveFn>(vfunc(itemMod, 0x00, 0x40))(itemMod, index);
}

inline int workGetInt(void* workMod, u32 id) {
    typedef int (*GetIntFn)(void*, u32);
    return reinterpret_cast<GetIntFn>(vfunc(workMod, 0x00, 0x18))(workMod, id);
}

inline void workSetInt(void* workMod, int value, u32 id) {
    typedef void (*SetIntFn)(void*, int, u32);
    reinterpret_cast<SetIntFn>(vfunc(workMod, 0x00, 0x1C))(workMod, value, id);
}

inline int workIsFlag(void* workMod, u32 id) {
    typedef int (*IsFlagFn)(void*, u32);
    return reinterpret_cast<IsFlagFn>(vfunc(workMod, 0x00, 0x4C))(workMod, id);
}

inline void animCmdInterpret(void* animCmdMod, float dt, void* acc, const u16* mask) {
    typedef void (*InterpFn)(void*, float, void*, const u16*);
    reinterpret_cast<InterpFn>(vfunc(animCmdMod, 0x00, 0x10))(animCmdMod, dt, acc, mask);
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

} // anonymous namespace

extern "C" {

// 1. Pre-initStatus (0x8077FDCC): Run Action Entry + Stack 9 (mask = 5 = 1 | 4)
//    at P_prev BEFORE Stock 3.2.1's EscapeAir::initStatus ($80884FD8) displaces
//    the fighter to P_0. Uses clean, untouched Area #7 contacts at P_prev.
void igOnPreInitStatus(void* statusMod, void* acc) {
    if (!isEligibleAirDodgeFighter(statusMod, acc)) return;

    u8* workMod = modWork(acc);
    if (workIsFlag(workMod, WORK_LA_BIT_4) != 0) return;
    if (workGetInt(workMod, WORK_RA_BASIC0) != 0) return;

    s_preInitStatusMod = statusMod;
    const u16 mask5 = 5;
    animCmdInterpret(modAnimCmd(acc), 0.0f, acc, &mask5);
}

// 2. Post-initStatus (0x8077FE2C): Decide whether Brawl's normal interpretCmd(0, 5)
//    should run (for P_0 check) or be skipped (to prevent same-frame drop or double tick).
//    Returns 1 to SKIP 0x8077FE38..0x8077FE60, or 0 to let Brawl run it.
u32 igOnPostInitStatus(void* statusMod, void* acc) {
    if (s_preInitStatusMod != statusMod) return 0;
    s_preInitStatusMod = 0;

    // If P_prev already caught an item (or we are no longer eligible), skip P_0.
    // Prevents Stack 9's throw/drop subroutine (0x80FADBB4) from dropping it same-frame
    // and keeps RA-Basic[0] == 1 (exact 5-frame pickup window).
    if (!isEligibleAirDodgeFighter(statusMod, acc)) return 1;

    u8* workMod = modWork(acc);
    if (workIsFlag(workMod, WORK_LA_BIT_4) != 0) return 1;
    if (workGetInt(workMod, WORK_RA_BASIC0) != 1) return 1;

    // If initStatus did not displace the fighter (PPlusWavelandFix's descending pre-move pass),
    // skip here so P_0 runs natively at 0x80780248 after Process_Update moves and refreshes areas.
    u8* postureMod = modPosture(acc);
    const float curX  = *reinterpret_cast<float*>(postureMod + 0x0C);
    const float curY  = *reinterpret_cast<float*>(postureMod + 0x10);
    const float prevX = *reinterpret_cast<float*>(postureMod + 0x18);
    const float prevY = *reinterpret_cast<float*>(postureMod + 0x1C);
    if (curX == prevX && curY == prevY) return 1;

    // Stock 3.2.1 FixPos path moved to P_0 and refreshed gfAreaManager to P_0,
    // and P_prev did not catch an item: reset RA-Basic[0] to 0 and let Brawl's
    // interpretCmd(0, 5) tick Stack 9 once at P_0 (ending Frame 0 with RA-Basic[0] == 1).
    workSetInt(workMod, 0, WORK_RA_BASIC0);
    return 0;
}

// 3. processFixPosition (0x80780248): P_0 coverage when composed with
//    pre-movement EscapeAir (PPlusWavelandFix). Returns 0 to run interpretCmd(1.0, 29),
//    else 1 to preserve Brawl's skip.
u32 igOnStatusFixPosChanged(void* statusMod, void* acc) {
    if (!isEligibleAirDodgeFighter(statusMod, acc)) return 1;

    u8* workMod = modWork(acc);
    if (workIsFlag(workMod, WORK_LA_BIT_4) != 0) return 1;
    if (workGetInt(workMod, WORK_RA_BASIC0) != 1) return 1;

    workSetInt(workMod, 0, WORK_RA_BASIC0);
    return 0;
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

// 0x8077FE2C: orig li r0, 0; live r29 = statusMod, r31 = acc (r3 is dead here)
asm void hookChangeStatusPostInit() {
    nofralloc
    lwz     r0, 52(r29)
    cmpwi   r0, 0x21
    bne+    ret_run

    stwu    r1, -0x10(r1)
    mflr    r0
    stw     r0, 0x08(r1)
    mr      r3, r29
    mr      r4, r31
    bl      igOnPostInitStatus
    lwz     r0, 0x08(r1)
    mtlr    r0
    addi    r1, r1, 0x10

    cmpwi   r3, 0
    bne-    ret_skip

ret_run:
    li      r0, 0
    lis     r12, 0x8077
    ori     r12, r12, 0xFE30
    mtctr   r12
    bctr

ret_skip:
    li      r0, 0
    stb     r0, 127(r29)
    lis     r12, 0x8077
    ori     r12, r12, 0xFE64
    mtctr   r12
    bctr
}

// 0x80780248: orig lbz r0, 124(r30); live r30 = statusMod, r31 = acc
asm void hookStatusFixPosChanged() {
    nofralloc
    lbz     r0, 124(r30)
    cmpwi   r0, 0
    beq+    ret_normal

    stwu    r1, -0x10(r1)
    mflr    r0
    stw     r0, 0x08(r1)
    mr      r3, r30
    mr      r4, r31
    bl      igOnStatusFixPosChanged
    mr      r0, r3
    lwz     r3, 0x08(r1)
    mtlr    r3
    addi    r1, r1, 0x10

ret_normal:
    lis     r12, 0x8078
    ori     r12, r12, 0x024C
    mtctr   r12
    bctr
}

static Syringe::PluginMeta s_meta = {
    "PPlusItemGrabFix",
    "skier",
    { 1, 0, 0 },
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
        api->sySimpleHookRel(ADDR_CHANGE_STATUS_PRE_INIT,  reinterpret_cast<const void*>(hookChangeStatusPreInit),  MODULE_SORA_MELEE);
        api->sySimpleHookRel(ADDR_CHANGE_STATUS_POST_INIT, reinterpret_cast<const void*>(hookChangeStatusPostInit), MODULE_SORA_MELEE);
        api->sySimpleHookRel(ADDR_STATUS_FIXPOS_CHANGED,   reinterpret_cast<const void*>(hookStatusFixPosChanged),  MODULE_SORA_MELEE);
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
