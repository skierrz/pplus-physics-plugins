#include <OS/OSError.h>
#include <types.h>
#include "syringe_v060.hpp"

// ============================================================================
// Standalone Plugin: PPlusWavelandFix.rel (rel_id 0x5022)
// Target: Unmodified Stock Project+ 3.2.1 (ZERO RSBE01.GCT / NETPLAY.GCT edits)
// Composable with PPlusItemGrabFix.rel (100% disjoint hook addresses)
//
// Scope:
//   1. Removes forced normal Landing on the last airborne frame for wavelands:
//      Only when airborne AND descending (vy <= 0.0), allows EscapeAir (0x21)
//      ahead of movement/landing collision while preserving Frame-0 anim = 0.0.
//      On Frame 0 post-ground.update (0x8070FC98), keeps EscapeAir's natural
//      Frame-0 ECB only when the air-dodge is horizontal/downward (delta.y <= 0),
//      Frame 0 strictly lowers the ECB bottom, and stRayCheck confirms the swept
//      bottom path hits an upward-facing floor, slope, or pass-through platform
//      (restoring Melee-style Frame-1 falling horizontal/shallow wavelands while
//      preserving prevDiamond + (dx, dy) for tucked-ECB fighters and offstage
//      ledge-corner clearances).
//   2. Removes forced normal Landing on the exact landing frame for double-jumps:
//      In Process_MapCorrection (0x8070FE50), right after ground.correct() and
//      BEFORE situation.update() (so situation is still SIT_AIR and mid-air jump
//      counts have NOT been reset), if an airborne fighter just touched floor
//      (isTouch(8) && !isAttachCliff && !isStop && status != EscapeAir), checks
//      Brawl's own statusCheckTransition allowlisted strictly to JumpAerial (0x0C)
//      and Fly (0x0D). Reuses Stock 3.2.1's $8086BE60 / $8086C28C+$8086C2E8 hooks
//      directly and preserves prevY + prevDiamond + (dx, 0) + testCollision for
//      motion-driven DJC characters (zero ECB change on Frame 0). Leaves ALL
//      mid-air DJs, ALL rising DJs, ALL ledgedashes, and ALL normal landings
//      100% untouched on Stock P+ 3.2.1.
//   3. Restores Legacy P+ 2.79 waveland speed/distance:
//      When landing in Process_MapCorrection (0x8070FE68) from EscapeAir after
//      >= 1 airborne frames while directional drift is still active (!RA-Bit[16]),
//      undoes Stock 3.2.1's single extra 0.9x decay (* 10.0f / 9.0f), restoring
//      exact 3.10 * 0.9^k Legacy waveland speeds without buffing mid-air travel.
//
// Hooks (8 hooks, all unhooked in Stock P+ 3.2.1 sora_melee.rel, zero overlap with PPlusItemGrabFix):
//   - 0x8070F7D4: StageObject::processUpdate (pre-execStatus, vy <= 0 EscapeAir check)
//   - 0x8070F7F8: StageObject::processUpdate (post-execStatus, EscapeAir F0 anim = 0.0 hold)
//   - 0x8070FC98: StageObject::processUpdate (post-ground.update, lower-only EscapeAir F0 ECB guard)
//   - 0x8070FE50: StageObject::processMapCorrection (pre-situation.update, landing-frame DJ rescue)
//   - 0x8070FE68: StageObject::processMapCorrection (post-situation.update, undo extra 0.9x decay)
//   - 0x8077F194: soStatusModuleImpl::checkTransition (allowlist mode 1: 0x21; mode 2: 0x0C/0x0D)
//   - 0x8077F23C: soStatusModuleImpl::checkTransition (defer buffered inputs during pre-move)
//   - 0x80884F3C: EscapeAir::initStatus (skip Stock 3.2.1 $80884FD8 FixPos teleport in mode 1)
// ============================================================================

extern "C" u8 g_wlPreMoveMode = 0; // 0=off, 1=EscapeAir pre-move, 2=Landing-frame DJ/Fly rescue

namespace {

static const int MODULE_SORA_MELEE = 27;

static const u32 ADDR_PROCESS_UPDATE_PRE_EXEC  = 0x8070F7D4; // cmpwi r31, 0
static const u32 ADDR_PROCESS_UPDATE_POST_EXEC = 0x8070F7F8; // lwz r4, 216(r29)
static const u32 ADDR_PROCESS_UPDATE_POST_GND  = 0x8070FC98; // lwz r3, 216(r29)
static const u32 ADDR_MAP_CORRECTION_PRE_SIT   = 0x8070FE50; // lwz r3, 216(r30)
static const u32 ADDR_MAP_CORRECTION_POST_SIT  = 0x8070FE68; // lwz r12, 60(r29)
static const u32 ADDR_CHECK_TRANSITION_GATE    = 0x8077F194; // cmpwi r4, -1
static const u32 ADDR_CHECK_TRANSITION_BUF     = 0x8077F23C; // cmpwi r3, 0
static const u32 ADDR_ESCAPE_AIR_POST_INIT     = 0x80884F3C; // li r4, 0

static const u32 FN_TASK_SCHEDULER_GET_INSTANCE = 0x8002E30C;
static const u32 FN_REFRESH_ECB_DIAMOND         = 0x80132BA0; // Stock P+ 3.2.1 Physics.asm helper
static const u32 FN_ST_RAY_CHECK                = 0x809326D8; // stRayCheck (floors + passable platforms)

static const u32 ST_JUMP_AERIAL = 0x0C;
static const u32 ST_FLY         = 0x0D;
static const u32 ST_ESCAPE_AIR  = 0x21;
static const u32 SIT_GROUND     = 0;
static const u32 SIT_AIR        = 2;

static const u32 WORK_RA_BIT_16 = 0x22000010; // EscapeAir directional drift finished flag
static const u32 WORK_RA_BIT_18 = 0x22000012; // EscapeAir from damage/tumble flag
static const u32 WORK_RA_BIT_19 = 0x22000013; // EscapeAir from damage/hitstun flag

struct Vec2f {
    float x;
    float y;
};

struct Vec3f {
    float x;
    float y;
    float z;
};

inline u8* ptrAt(void* base, u32 offset) {
    return *reinterpret_cast<u8**>(static_cast<u8*>(base) + offset);
}

inline void* vfunc(void* obj, u32 vtablePtrOff, u32 slotOff) {
    u8* vt = *reinterpret_cast<u8**>(static_cast<u8*>(obj) + vtablePtrOff);
    return *reinterpret_cast<void**>(vt + slotOff);
}

inline u8* getModuleEnum(void* acc) { return ptrAt(acc, 0xD8); }
inline u8* modModel(void* acc)      { return ptrAt(getModuleEnum(acc), 0x04); }
inline u8* modMotion(void* acc)     { return ptrAt(getModuleEnum(acc), 0x08); }
inline u8* modPosture(void* acc)    { return ptrAt(getModuleEnum(acc), 0x0C); }
inline u8* modGround(void* acc)     { return ptrAt(getModuleEnum(acc), 0x10); }
inline u8* modSituation(void* acc)  { return ptrAt(getModuleEnum(acc), 0x14); }
inline u8* modStop(void* acc)       { return ptrAt(getModuleEnum(acc), 0x44); }
inline u8* modWork(void* acc)       { return ptrAt(getModuleEnum(acc), 0x64); }
inline u8* modStatus(void* acc)     { return ptrAt(getModuleEnum(acc), 0x70); }
inline u8* modKinetic(void* acc)    { return ptrAt(getModuleEnum(acc), 0x7C); }

inline int stageObjectGetKind(void* stageObj) {
    typedef int (*GetKindFn)(void*);
    return reinterpret_cast<GetKindFn>(vfunc(stageObj, 0x3C, 0xA4))(stageObj);
}

inline u8* taskSchedulerGetInstance() {
    typedef u8* (*GetInstFn)();
    return reinterpret_cast<GetInstFn>(FN_TASK_SCHEDULER_GET_INSTANCE)();
}

inline void refreshEcbDiamond(void* acc, int mode) {
    typedef void (*RefreshFn)(void*, int);
    reinterpret_cast<RefreshFn>(FN_REFRESH_ECB_DIAMOND)(acc, mode);
}

inline u32 statusGetKind(void* statusMod) {
    return *reinterpret_cast<u32*>(static_cast<u8*>(statusMod) + 0x34);
}

inline u8 statusChangedThisFrame(void* statusMod) {
    return *(static_cast<u8*>(statusMod) + 0x7C);
}

inline int statusGetPrevKind(void* statusMod, u32 index) {
    typedef int (*PrevFn)(void*, u32);
    return reinterpret_cast<PrevFn>(vfunc(statusMod, 0x00, 0x88))(statusMod, index);
}

inline void statusCheckTransition(void* statusMod, void* acc) {
    typedef void (*CheckFn)(void*, void*);
    reinterpret_cast<CheckFn>(vfunc(statusMod, 0x00, 0x5C))(statusMod, acc);
}

inline u32 situationGetKind(void* sitMod) {
    return *reinterpret_cast<u32*>(static_cast<u8*>(sitMod) + 0x2C);
}

inline int stopIsStop(void* stopMod) {
    typedef int (*StopFn)(void*);
    return reinterpret_cast<StopFn>(vfunc(stopMod, 0x00, 0x2C))(stopMod);
}

inline void modelClearSetUpMtx(void* modelMod) {
    typedef void (*ClearFn)(void*);
    reinterpret_cast<ClearFn>(vfunc(modelMod, 0x08, 0x24))(modelMod);
}

inline void groundSetPassableCheck(void* groundMod, int enable, int arg2) {
    typedef void (*PassFn)(void*, int, int);
    reinterpret_cast<PassFn>(vfunc(groundMod, 0x08, 0x68))(groundMod, enable, arg2);
}

inline int groundIsTouch(void* groundMod, u32 flag, int index) {
    // Verified in soSituationModuleImpl::update @ 0x80740320..0x8074032C (+0xE4)
    typedef int (*TouchFn)(void*, u32, int);
    return reinterpret_cast<TouchFn>(vfunc(groundMod, 0x08, 0xE4))(groundMod, flag, index);
}

inline int groundIsAttachCliff(void* groundMod, int index) {
    // Verified in soSituationModuleImpl::update @ 0x80740348..0x80740354 (+0x90)
    typedef int (*CliffFn)(void*, int);
    return reinterpret_cast<CliffFn>(vfunc(groundMod, 0x08, 0x90))(groundMod, index);
}

inline int workIsFlag(void* workMod, u32 id) {
    typedef int (*IsFlagFn)(void*, u32);
    return reinterpret_cast<IsFlagFn>(vfunc(workMod, 0x00, 0x4C))(workMod, id);
}

inline void workOnFlag(void* workMod, u32 id) {
    typedef void (*OnFlagFn)(void*, u32);
    reinterpret_cast<OnFlagFn>(vfunc(workMod, 0x00, 0x50))(workMod, id);
}

inline float kineticGetSumSpeedY(void* kineticMod, u16 attr) {
    typedef u64 (*SumSpeedFn)(void*, const u16*);
    u64 packed = reinterpret_cast<SumSpeedFn>(vfunc(kineticMod, 0x00, 0x3C))(kineticMod, &attr);
    union { u32 bits; float f; } conv;
    conv.bits = static_cast<u32>(packed & 0xFFFFFFFFu);
    return conv.f;
}

inline void collShapeCopy(void* dst, void* src, void* vtObj) {
    typedef void (*SetFn)(void*, void*);
    reinterpret_cast<SetFn>(vfunc(vtObj, 0x00, 0x40))(dst, src);
}

inline void collShapeMove(void* shape, const Vec2f* delta, void* vtObj) {
    typedef void (*MoveFn)(void*, const Vec2f*);
    reinterpret_cast<MoveFn>(vfunc(vtObj, 0x00, 0x3C))(shape, delta);
}

inline int stageRayCheck(Vec3f* pos, Vec3f* dir, Vec3f* outHitPos, Vec3f* outNormal) {
    // Verified in mem1.bin @ 0x809326D8 (and Stock P+ 3.2.1 $80884FD8 @ 0x80579FF8):
    // r7=1 (include passable platforms), r8=0 (all stage coll), r9=0 (front-face only), r10=1 (fighter mask)
    typedef int (*RayCheckFn)(Vec3f*, Vec3f*, Vec3f*, Vec3f*, int, void*, int, u8);
    return reinterpret_cast<RayCheckFn>(FN_ST_RAY_CHECK)(pos, dir, outHitPos, outNormal, 1, 0, 0, 1);
}

} // anonymous namespace

extern "C" {

// 1. Pre-execStatus (0x8070F7D4): Descending-only (vy <= 0.0) EscapeAir check.
void wlOnPreExecStatus(void* stageObj, void* acc) {
    if (stageObjectGetKind(stageObj) != 0) return;
    if (situationGetKind(modSituation(acc)) != SIT_AIR) return;

    if (kineticGetSumSpeedY(modKinetic(acc), 1) > 0.0f) return;

    u8* statusMod = modStatus(acc);
    if (statusGetKind(statusMod) == ST_ESCAPE_AIR) return;

    u8* sched = taskSchedulerGetInstance();
    if (!sched) return;

    const u8 savedProcType = sched[1];
    sched[1] = 6;
    g_wlPreMoveMode = 1;

    statusCheckTransition(statusMod, acc);

    if (statusChangedThisFrame(statusMod) != 0 && statusGetKind(statusMod) == ST_ESCAPE_AIR) {
        groundSetPassableCheck(modGround(acc), 1, 0);
    }

    g_wlPreMoveMode = 0;
    sched[1] = savedProcType;
}

// 2. EscapeAir::initStatus post-AirDodge.asm (0x80884F3C):
void wlOnEscapeAirPostInit(void* acc) {
    const int prev = statusGetPrevKind(modStatus(acc), 0);
    u8* workMod = modWork(acc);
    if (prev == 73) {
        workOnFlag(workMod, WORK_RA_BIT_18);
    } else if ((prev >= 69 && prev < 73) || prev == 192) {
        workOnFlag(workMod, WORK_RA_BIT_18);
        workOnFlag(workMod, WORK_RA_BIT_19);
    }
}

// 3. Post-execStatus (0x8070F7F8): Hold EscapeAir Frame-0 anim = 0.0.
u32 wlOnPostExecStatus(void* stageObj, void* acc) {
    if (stageObjectGetKind(stageObj) != 0) return 0;

    u8* statusMod = modStatus(acc);
    if (statusChangedThisFrame(statusMod) == 0) return 0;
    if (statusGetKind(statusMod) != ST_ESCAPE_AIR) return 0;

    u8* motion = modMotion(acc);
    motion[0x164] |= 0x08;
    modelClearSetUpMtx(modModel(acc));
    return 1;
}

// 4. Post-ground.update (0x8070FC98): Floor-verified lower-only Frame-0 ECB
//    guard on pre-moved descending EscapeAir. Keeps EscapeAir's natural Frame-0
//    ECB only when the air-dodge is horizontal/downward (delta.y <= 0), Frame 0
//    strictly lowers the ECB bottom, and the swept bottom path intersects an
//    upward-facing floor, slope, or pass-through platform (never a vertical wall
//    or ceiling). Preserves prevDiamond + (dx, dy) everywhere else so tucked-ECB
//    fighters (Mewtwo, Kirby, Peach, Yoshi) and offstage corner recoveries
//    (Ganondorf, King Dedede) keep exact Frame-0 clearance with zero wall bonks.
void wlOnPostGroundUpdate(void* stageObj, void* acc) {
    if (stageObjectGetKind(stageObj) != 0) return;

    u8* statusMod = modStatus(acc);
    if (statusChangedThisFrame(statusMod) == 0) return;
    if (statusGetKind(statusMod) != ST_ESCAPE_AIR) return;

    u8* groundMod = modGround(acc);
    u8* g28 = ptrAt(groundMod, 0x28);
    if (!g28) return;
    u8* collStatus = ptrAt(g28, 0x10);
    if (!collStatus) return;
    u8* prevDiamond = ptrAt(collStatus, 0x5C);
    u8* curDiamond  = ptrAt(collStatus, 0x60);
    if (!prevDiamond || !curDiamond || prevDiamond == curDiamond) return;

    u8* postureMod = modPosture(acc);
    const float curX  = *reinterpret_cast<float*>(postureMod + 0x0C);
    const float curY  = *reinterpret_cast<float*>(postureMod + 0x10);
    const float prevX = *reinterpret_cast<float*>(postureMod + 0x18);
    const float prevY = *reinterpret_cast<float*>(postureMod + 0x1C);
    Vec2f delta = { curX - prevX, curY - prevY };

    // grCollShapeRhombus::m_bottom lives at +0x14 (x) and +0x18 (y).
    const float curBottomX  = *reinterpret_cast<float*>(curDiamond  + 0x14);
    const float curBottomY  = *reinterpret_cast<float*>(curDiamond  + 0x18);
    const float prevBottomX = *reinterpret_cast<float*>(prevDiamond + 0x14);
    const float prevBottomY = *reinterpret_cast<float*>(prevDiamond + 0x18);
    if (delta.y <= 0.0f && curBottomY < prevBottomY + delta.y) {
        Vec3f rayPos = { prevBottomX, prevBottomY, 0.0f };
        Vec3f rayDir = { curBottomX - prevBottomX, curBottomY - prevBottomY, 0.0f };
        Vec3f hitPos = { 0.0f, 0.0f, 0.0f };
        Vec3f hitNrm = { 0.0f, 0.0f, 0.0f };
        if (stageRayCheck(&rayPos, &rayDir, &hitPos, &hitNrm) != 0) {
            const float nx = hitNrm.x;
            const float ny = hitNrm.y;
            if (ny > 0.0f && (ny * ny) > 0.35f * (nx * nx + ny * ny)) {
                return;
            }
        }
    }

    collShapeCopy(curDiamond, prevDiamond, curDiamond);
    collShapeMove(curDiamond, &delta, curDiamond);
}

// 5. Pre-situation.update in processMapCorrection (0x8070FE50):
//    Lowest-blast-radius landing-frame double-jump rescue.
//    Only fires when an airborne fighter JUST contacted floor in ground.correct()
//    and BEFORE situation.update() has switched to SIT_GROUND or reset jump counts.
//    Leaves ALL mid-air DJs, rising DJs, ledgedashes, and normal landings untouched.
void wlOnPreSitUpdate(void* stageObj, void* acc) {
    if (stageObjectGetKind(stageObj) != 0) return;
    if (situationGetKind(modSituation(acc)) != SIT_AIR) return;

    u8* groundMod = modGround(acc);
    if (groundIsTouch(groundMod, 8, 0) != 1) return;
    if (groundIsAttachCliff(groundMod, 0) != 0) return;
    if (stopIsStop(modStop(acc)) != 0) return;

    u8* statusMod = modStatus(acc);
    if (statusGetKind(statusMod) == ST_ESCAPE_AIR) return;

    u8* sched = taskSchedulerGetInstance();
    if (!sched) return;

    u8* postureMod = modPosture(acc);
    const float landedY = *reinterpret_cast<float*>(postureMod + 0x10);
    const float prevY   = *reinterpret_cast<float*>(postureMod + 0x1C);

    const u8 savedProcType = sched[1];
    sched[1] = 6;
    g_wlPreMoveMode = 2;

    statusCheckTransition(statusMod, acc);

    g_wlPreMoveMode = 0;
    sched[1] = savedProcType;

    const u32 newSt = statusGetKind(statusMod);
    if (statusChangedThisFrame(statusMod) != 0 && (newSt == ST_JUMP_AERIAL || newSt == ST_FLY)) {
        // Standard jumpers ($8086BE60) and multi-jumpers ($8086C28C/$8086C2E8) already
        // set curY = prevY + jump_vy - gravity and ran $80132BA0(acc, 2).
        // Motion-driven DJC jumpers (Mewtwo/Yoshi/Ness/Peach/Lucas) do not call $8086BE60,
        // leaving curY snapped at landedY:
        //   1. Restore airborne prevY and call refreshEcbDiamond(acc, 0) so ground.update(0)
        //      + testCollision clear the stale floor-touch flag cleanly before situation.update().
        //   2. Restore curDiamond = prevDiamond + (curX - prevX, 0) so Frame-0 ECB stays
        //      bit-exact on the airborne Fall ECB (strict zero ECB lift on Frame 0, matching
        //      Stock 3.2.1 off=-2 DJC to 4 decimal places).
        float* curYPtr = reinterpret_cast<float*>(postureMod + 0x10);
        if (*curYPtr == landedY) {
            *curYPtr = prevY;
            refreshEcbDiamond(acc, 0);
            u8* g28 = ptrAt(groundMod, 0x28);
            u8* collStatus  = g28 ? ptrAt(g28, 0x10) : 0;
            u8* prevDiamond = collStatus ? ptrAt(collStatus, 0x5C) : 0;
            u8* curDiamond  = collStatus ? ptrAt(collStatus, 0x60) : 0;
            if (prevDiamond && curDiamond && prevDiamond != curDiamond) {
                const float curX  = *reinterpret_cast<float*>(postureMod + 0x0C);
                const float prevX = *reinterpret_cast<float*>(postureMod + 0x18);
                Vec2f delta = { curX - prevX, 0.0f };
                collShapeCopy(curDiamond, prevDiamond, curDiamond);
                collShapeMove(curDiamond, &delta, curDiamond);
            }
        }
    }
}

// 6. Post-situation.update in processMapCorrection (0x8070FE68):
//    Undo Stock 3.2.1's extra 0.9x decay on EscapeAir landings (ea >= 1).
void wlOnPostMapCorrection(void* stageObj, void* acc) {
    if (stageObjectGetKind(stageObj) != 0) return;

    u8* statusMod = modStatus(acc);
    if (statusGetKind(statusMod) != ST_ESCAPE_AIR) return;
    if (statusChangedThisFrame(statusMod) != 0) return;
    if (situationGetKind(modSituation(acc)) != SIT_GROUND) return;
    if (workIsFlag(modWork(acc), WORK_RA_BIT_16) != 0) return;

    u8* stopEnergy = ptrAt(modKinetic(acc), 0x4C);
    if (!stopEnergy) return;

    float* vxPtr = reinterpret_cast<float*>(stopEnergy + 0x08);
    *vxPtr = (*vxPtr) * (10.0f / 9.0f);
}

// ============================================================================
// PPC Assembly Trampolines
// ============================================================================

// 0x8070F7D4: orig cmpwi r31, 0; live r28=StageObject*, r29=acc, r31=slowSkip
asm void hookProcessUpdatePreExec() {
    nofralloc
    cmpwi   r31, 0
    bne-    ret_normal

    stwu    r1, -0x10(r1)
    mflr    r0
    stw     r0, 0x08(r1)
    mr      r3, r28
    mr      r4, r29
    bl      wlOnPreExecStatus
    lwz     r0, 0x08(r1)
    mtlr    r0
    addi    r1, r1, 0x10

ret_normal:
    cmpwi   r31, 0
    lis     r12, 0x8070
    ori     r12, r12, 0xF7D8
    mtctr   r12
    bctr
}

// 0x8070F7F8: orig lwz r4, 216(r29); live r28=StageObject*, r29=acc, r31=slowSkip
asm void hookProcessUpdatePostExec() {
    nofralloc
    cmpwi   r31, 0
    bne-    ret_normal

    stwu    r1, -0x10(r1)
    mflr    r0
    stw     r0, 0x08(r1)
    mr      r3, r28
    mr      r4, r29
    bl      wlOnPostExecStatus
    lwz     r0, 0x08(r1)
    mtlr    r0
    addi    r1, r1, 0x10

    cmpwi   r3, 0
    bne-    ret_skip_to_f818

ret_normal:
    lwz     r4, 216(r29)
    lis     r12, 0x8070
    ori     r12, r12, 0xF7FC
    mtctr   r12
    bctr

ret_skip_to_f818:
    lis     r12, 0x8070
    ori     r12, r12, 0xF818
    mtctr   r12
    bctr
}

// 0x8070FC98: orig lwz r3, 216(r29); live r28=StageObject*, r29=acc, r30=isStop
asm void hookProcessUpdatePostGround() {
    nofralloc
    cmpwi   r30, 0
    bne-    ret_normal

    stwu    r1, -0x10(r1)
    mflr    r0
    stw     r0, 0x08(r1)
    mr      r3, r28
    mr      r4, r29
    bl      wlOnPostGroundUpdate
    lwz     r0, 0x08(r1)
    mtlr    r0
    addi    r1, r1, 0x10

ret_normal:
    lwz     r3, 216(r29)
    lis     r12, 0x8070
    ori     r12, r12, 0xFC9C
    mtctr   r12
    bctr
}

// 0x8070FE50: orig lwz r3, 216(r30); live r29=StageObject*, r30=acc, r31=1 (slowActive)
asm void hookMapCorrectionPreSit() {
    nofralloc
    stwu    r1, -0x10(r1)
    mflr    r0
    stw     r0, 0x08(r1)
    mr      r3, r29
    mr      r4, r30
    bl      wlOnPreSitUpdate
    lwz     r0, 0x08(r1)
    mtlr    r0
    addi    r1, r1, 0x10

    lwz     r3, 216(r30)
    lis     r12, 0x8070
    ori     r12, r12, 0xFE54
    mtctr   r12
    bctr
}

// 0x8070FE68: orig lwz r12, 60(r29); live r29=StageObject*, r30=acc, r31=slowActive
// NOTE: r12 MUST hold *(u32*)(r29 + 60) on entry to 0x8070FE6C.
asm void hookMapCorrectionPostSit() {
    nofralloc
    cmplwi  r31, 1
    bne-    ret_normal

    stwu    r1, -0x10(r1)
    mflr    r0
    stw     r0, 0x08(r1)
    mr      r3, r29
    mr      r4, r30
    bl      wlOnPostMapCorrection
    lwz     r0, 0x08(r1)
    mtlr    r0
    addi    r1, r1, 0x10

ret_normal:
    lis     r12, 0x8070
    ori     r12, r12, 0xFE6C
    mtctr   r12
    lwz     r12, 60(r29)
    bctr
}

// 0x8077F194: orig cmpwi r4, -1;
//   mode 1: allow ST_ESCAPE_AIR (0x21) only
//   mode 2: allow ST_JUMP_AERIAL (0x0C) or ST_FLY (0x0D) only
asm void hookCheckTransitionGate() {
    nofralloc
    lis     r12, g_wlPreMoveMode@ha
    lbz     r12, g_wlPreMoveMode@l(r12)
    cmpwi   r12, 0
    beq+    allow_normal

    cmpwi   r12, 1
    bne-    check_dj_mode
    cmpwi   r4, 0x21
    beq-    allow_normal
    b       reject_trans

check_dj_mode:
    cmpwi   r4, 0x0C
    beq-    allow_normal
    cmpwi   r4, 0x0D
    beq-    allow_normal

reject_trans:
    li      r3, 0
    lis     r12, 0x8077
    ori     r12, r12, 0xF3EC
    mtctr   r12
    bctr

allow_normal:
    cmpwi   r4, -1
    lis     r12, 0x8077
    ori     r12, r12, 0xF198
    mtctr   r12
    bctr
}

// 0x8077F23C: orig cmpwi r3, 0; defer buffered input log during pre-move / rescue passes
asm void hookCheckTransitionBuf() {
    nofralloc
    lis     r12, g_wlPreMoveMode@ha
    lbz     r12, g_wlPreMoveMode@l(r12)
    cmpwi   r12, 0
    beq+    normal_buf
    li      r3, 0
normal_buf:
    cmpwi   r3, 0
    lis     r12, 0x8077
    ori     r12, r12, 0xF240
    mtctr   r12
    bctr
}

// 0x80884F3C: orig li r4, 0 (inside EscapeAir::initStatus right after AirDodge.asm)
// Only bypass Stock 3.2.1's $80884FD8 FixPosition teleport in mode 1 (EscapeAir pre-move).
asm void hookEscapeAirPostInit() {
    nofralloc
    lis     r12, g_wlPreMoveMode@ha
    lbz     r12, g_wlPreMoveMode@l(r12)
    cmpwi   r12, 1
    bne+    stock_path

    stwu    r1, -0x10(r1)
    mr      r3, r30
    bl      wlOnEscapeAirPostInit
    addi    r1, r1, 0x10
    lis     r12, 0x8088
    ori     r12, r12, 0x5024
    mtctr   r12
    bctr

stock_path:
    li      r4, 0
    lis     r12, 0x8088
    ori     r12, r12, 0x4F40
    mtctr   r12
    bctr
}

static Syringe::PluginMeta s_meta = {
    "PPlusWavelandFix",
    "skier",
    { 1, 2, 1 },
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
        api->sySimpleHookRel(ADDR_PROCESS_UPDATE_PRE_EXEC,  reinterpret_cast<const void*>(hookProcessUpdatePreExec),    MODULE_SORA_MELEE);
        api->sySimpleHookRel(ADDR_PROCESS_UPDATE_POST_EXEC, reinterpret_cast<const void*>(hookProcessUpdatePostExec),   MODULE_SORA_MELEE);
        api->sySimpleHookRel(ADDR_PROCESS_UPDATE_POST_GND,  reinterpret_cast<const void*>(hookProcessUpdatePostGround), MODULE_SORA_MELEE);
        api->sySimpleHookRel(ADDR_MAP_CORRECTION_PRE_SIT,   reinterpret_cast<const void*>(hookMapCorrectionPreSit),     MODULE_SORA_MELEE);
        api->sySimpleHookRel(ADDR_MAP_CORRECTION_POST_SIT,  reinterpret_cast<const void*>(hookMapCorrectionPostSit),    MODULE_SORA_MELEE);
        api->sySimpleHookRel(ADDR_CHECK_TRANSITION_GATE,    reinterpret_cast<const void*>(hookCheckTransitionGate),     MODULE_SORA_MELEE);
        api->sySimpleHookRel(ADDR_CHECK_TRANSITION_BUF,     reinterpret_cast<const void*>(hookCheckTransitionBuf),      MODULE_SORA_MELEE);
        api->sySimpleHookRel(ADDR_ESCAPE_AIR_POST_INIT,     reinterpret_cast<const void*>(hookEscapeAirPostInit),       MODULE_SORA_MELEE);
        OSReport("[PPlusWavelandFix] Registered standalone hooks on sora_melee (zero GCT edits)\n");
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
