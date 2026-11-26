#include <OS/OSError.h>
#include "physics_hooks.hpp"

extern "C" u8 g_preMoveMode = PPlusPhysics::PREMOVE_OFF;

namespace PPlusPhysics {

namespace {

struct Vec2f {
    float x;
    float y;
};

struct Vec3f {
    float x;
    float y;
    float z;
};

// ============================================================================
// Verified Brawl Low-Level Helpers (all offsets audited against mem1.bin)
// ============================================================================

inline u8* ptrAt(void* base, u32 offset) {
    return *reinterpret_cast<u8**>(static_cast<u8*>(base) + offset);
}

inline void* vfunc(void* obj, u32 vtablePtrOff, u32 slotOff) {
    u8* vt = *reinterpret_cast<u8**>(static_cast<u8*>(obj) + vtablePtrOff);
    return *reinterpret_cast<void**>(vt + slotOff);
}

inline u8* getModuleEnum(void* moduleAccesser) {
    return ptrAt(moduleAccesser, 0xD8);
}

inline int stageObjectGetKind(void* stageObj) {
    typedef int (*GetKindFn)(void*);
    return reinterpret_cast<GetKindFn>(vfunc(stageObj, 0x3C, 0xA4))(stageObj);
}

inline u32 fighterGetCharId(void* stageObj) {
    return *reinterpret_cast<u32*>(static_cast<u8*>(stageObj) + 0x110);
}

inline bool isAlloy(u32 charId) {
    return (charId >= 0x32u && charId <= 0x35u);
}

inline u8* taskSchedulerGetInstance() {
    typedef u8* (*GetInstFn)();
    return reinterpret_cast<GetInstFn>(FN_TASK_SCHEDULER_GET_INSTANCE)();
}

// Module pointers from soModuleEnumeration (0xD8(moduleAccesser))
inline u8* modModel(void* acc)      { return ptrAt(getModuleEnum(acc), 0x04); }
inline u8* modMotion(void* acc)     { return ptrAt(getModuleEnum(acc), 0x08); }
inline u8* modPosture(void* acc)    { return ptrAt(getModuleEnum(acc), 0x0C); }
inline u8* modGround(void* acc)     { return ptrAt(getModuleEnum(acc), 0x10); }
inline u8* modSituation(void* acc)  { return ptrAt(getModuleEnum(acc), 0x14); }
inline u8* modStop(void* acc)       { return ptrAt(getModuleEnum(acc), 0x44); }
inline u8* modController(void* acc) { return ptrAt(getModuleEnum(acc), 0x5C); }
inline u8* modWork(void* acc)       { return ptrAt(getModuleEnum(acc), 0x64); }
inline u8* modAnimCmd(void* acc)    { return ptrAt(getModuleEnum(acc), 0x6C); }
inline u8* modStatus(void* acc)     { return ptrAt(getModuleEnum(acc), 0x70); }
inline u8* modKinetic(void* acc)    { return ptrAt(getModuleEnum(acc), 0x7C); }
inline u8* modSlow(void* acc)       { return ptrAt(getModuleEnum(acc), 0xB8); }

// Status helpers
inline u32 statusGetKind(void* statusMod) {
    return *reinterpret_cast<u32*>(static_cast<u8*>(statusMod) + 0x34);
}

inline u8 statusChangedThisFrame(void* statusMod) {
    return *(static_cast<u8*>(statusMod) + 0x7C);
}

// Previous action stored in ftStatusModule (+0x06, verified across Physics.asm & ButtonPresses.asm)
inline u16 ftStatusGetPrevAction(void* acc) {
    u8* ftStatus = ptrAt(acc, 0x7C);
    return *reinterpret_cast<u16*>(ftStatus + 0x06);
}

inline int statusGetPrevKind(void* statusMod, u32 index) {
    typedef int (*PrevFn)(void*, u32);
    return reinterpret_cast<PrevFn>(vfunc(statusMod, 0x00, 0x88))(statusMod, index);
}

inline void statusChangeRequest(void* statusMod, int status, void* acc) {
    typedef void (*ChangeFn)(void*, int, void*);
    reinterpret_cast<ChangeFn>(vfunc(statusMod, 0x00, 0x14))(statusMod, status, acc);
}

inline void statusCheckTransition(void* statusMod, void* acc) {
    typedef void (*CheckFn)(void*, void*);
    reinterpret_cast<CheckFn>(vfunc(statusMod, 0x00, 0x5C))(statusMod, acc);
}

// Model / Motion helpers
inline void modelClearSetUpMtx(void* modelMod) {
    typedef void (*ClearFn)(void*);
    reinterpret_cast<ClearFn>(vfunc(modelMod, 0x08, 0x24))(modelMod);
}

inline float motionGetEndFrame(void* motionMod) {
    typedef float (*EndFrameFn)(void*);
    return reinterpret_cast<EndFrameFn>(vfunc(motionMod, 0x00, 0x44))(motionMod);
}

inline float slowGetRate(void* slowMod) {
    typedef float (*RateFn)(void*);
    return reinterpret_cast<RateFn>(vfunc(slowMod, 0x08, 0x3C))(slowMod);
}

inline void animCmdInterpret(void* animCmdMod, float dt, void* acc, const u16* mask) {
    typedef void (*InterpFn)(void*, float, void*, const u16*);
    reinterpret_cast<InterpFn>(vfunc(animCmdMod, 0x00, 0x10))(animCmdMod, dt, acc, mask);
}

// Ground / Situation helpers
inline void groundSetPassableCheck(void* groundMod, int enable, int arg2) {
    typedef void (*PassFn)(void*, int, int);
    reinterpret_cast<PassFn>(vfunc(groundMod, 0x08, 0x68))(groundMod, enable, arg2);
}

inline void groundUpdate(void* groundMod, int flag) {
    typedef void (*UpdFn)(void*, int);
    reinterpret_cast<UpdFn>(vfunc(groundMod, 0x08, 0x34))(groundMod, flag);
}

inline void groundCorrect(void* groundMod) {
    typedef void (*CorrFn)(void*);
    reinterpret_cast<CorrFn>(vfunc(groundMod, 0x08, 0x4C))(groundMod);
}

inline u32 situationGetKind(void* sitMod) {
    return *reinterpret_cast<u32*>(static_cast<u8*>(sitMod) + 0x2C);
}

inline void situationUpdate(void* sitMod) {
    typedef void (*UpdFn)(void*);
    reinterpret_cast<UpdFn>(vfunc(sitMod, 0x00, 0x28))(sitMod);
}

// Stop / Work helpers
inline int stopIsStop(void* stopMod) {
    typedef int (*StopFn)(void*);
    return reinterpret_cast<StopFn>(vfunc(stopMod, 0x00, 0x2C))(stopMod);
}

inline int workGetInt(void* workMod, u32 id) {
    typedef int (*GetIntFn)(void*, u32);
    return reinterpret_cast<GetIntFn>(vfunc(workMod, 0x00, 0x18))(workMod, id);
}

// IMPORTANT: verified in mem1.bin (0x807ACA00) & so_work_manage_module_impl.h:
// value is r4 (arg 1), index is r5 (arg 2)!
inline void workSetInt(void* workMod, int value, u32 id) {
    typedef void (*SetIntFn)(void*, int, u32);
    reinterpret_cast<SetIntFn>(vfunc(workMod, 0x00, 0x1C))(workMod, value, id);
}

inline int workIsFlag(void* workMod, u32 id) {
    typedef int (*IsFlagFn)(void*, u32);
    return reinterpret_cast<IsFlagFn>(vfunc(workMod, 0x00, 0x4C))(workMod, id);
}

inline void workOnFlag(void* workMod, u32 id) {
    typedef void (*OnFlagFn)(void*, u32);
    reinterpret_cast<OnFlagFn>(vfunc(workMod, 0x00, 0x50))(workMod, id);
}

// Kinetic / Controller / Value helpers
inline u8* kineticGetEnergy(void* kineticMod, int id) {
    typedef u8* (*GetEnFn)(void*, int);
    return reinterpret_cast<GetEnFn>(vfunc(kineticMod, 0x00, 0x20))(kineticMod, id);
}

inline float kineticGetSumSpeedY(void* kineticMod, u16 attr) {
    // Verified in mem1.bin @ 0x8085E290..0x8085E2B0: returns packed Vec2f in r3 (x), r4 (y).
    typedef u64 (*SumSpeedFn)(void*, const u16*);
    u64 packed = reinterpret_cast<SumSpeedFn>(vfunc(kineticMod, 0x00, 0x3C))(kineticMod, &attr);
    union { u32 bits; float f; } conv;
    conv.bits = static_cast<u32>(packed & 0xFFFFFFFFu); // r4 on big-endian PPC
    return conv.f;
}

inline u32 controllerGetTrigger(void* ctrlMod) {
    typedef u32 (*TrigFn)(void*);
    return reinterpret_cast<TrigFn>(vfunc(ctrlMod, 0x00, 0xA0))(ctrlMod);
}

inline float controllerGetStickY(void* ctrlMod) {
    typedef float (*StickFn)(void*);
    return reinterpret_cast<StickFn>(vfunc(ctrlMod, 0x00, 0x50))(ctrlMod);
}

inline u32 controllerGetFlickY(void* ctrlMod) {
    typedef u32 (*FlickFn)(void*);
    return reinterpret_cast<FlickFn>(vfunc(ctrlMod, 0x00, 0x6C))(ctrlMod);
}

inline float valueGetConstFloat(void* acc, int id) {
    typedef float (*ConstFloatFn)(void*, int, int);
    return reinterpret_cast<ConstFloatFn>(FN_VALUE_GET_CONST_FLOAT)(acc, id, 0);
}

inline int valueGetConstInt(void* acc, int id) {
    typedef int (*ConstIntFn)(void*, int, int);
    return reinterpret_cast<ConstIntFn>(FN_VALUE_GET_CONST_INT)(acc, id, 0);
}

// Project+ Additional Info System (AIS, Memory.asm:129-136)
// ais[4] (+0x10) = framesAirborne, ais[5] (+0x14) = framesGrounded
inline u32* getFighterAIS(void* acc) {
    u8* workDirect = ptrAt(acc, 0x70);
    if (!workDirect) return 0;
    u8* laWork = ptrAt(workDirect, 0x20);
    if (!laWork) return 0;
    u8* laBasic = ptrAt(laWork, 0x0C);
    if (!laBasic) return 0;
    return *reinterpret_cast<u32**>(laBasic + 0x2D0);
}

// Shared helper: hold Frame-0 anim = 0.0, keep subaction animCmd in lockstep,
// and clear cached bone matrices before ground.update runs.
inline void holdFrame0AnimAndClearMtx(void* acc) {
    u8* motion = modMotion(acc);
    motion[0x164] |= 0x08;
    modelClearSetUpMtx(modModel(acc));
}

// Copy grCollShapeRhombus payload (+0x04..+0x3B, 56 bytes) via vtable +0x40 (0x80132BA4)
inline void collShapeCopy(void* dst, void* src, void* vtableSourceObj) {
    typedef void (*SetFn)(void*, void*);
    reinterpret_cast<SetFn>(vfunc(vtableSourceObj, 0x00, 0x40))(dst, src);
}

inline void collStatusTestCollision(void* collStatus) {
    typedef void (*TestFn)(void*);
    reinterpret_cast<TestFn>(FN_COLL_STATUS_TEST_COLLISION)(collStatus);
}

inline int stageRayCheck(Vec2f* start, Vec2f* delta, Vec3f* outPos, Vec3f* outNorm) {
    typedef int (*RayFn)(Vec2f*, Vec2f*, Vec3f*, Vec3f*, int, int, int, int);
    return reinterpret_cast<RayFn>(FN_ST_RAY_CHECK)(start, delta, outPos, outNorm, 1, 0, 0, 1);
}

} // anonymous namespace

// ============================================================================
// Hook Registration
// ============================================================================

void registerHooks(SyringeCore::CoreApi* api) {
    if (!api) return;

    api->sySimpleHookRel(ADDR_PROCESS_UPDATE_PRE_EXEC,  reinterpret_cast<const void*>(hookProcessUpdatePreExec),  MODULE_SORA_MELEE);
    api->sySimpleHookRel(ADDR_PROCESS_UPDATE_POST_EXEC, reinterpret_cast<const void*>(hookProcessUpdatePostExec), MODULE_SORA_MELEE);
    api->sySimpleHookRel(ADDR_CHECK_TRANSITION_GATE,    reinterpret_cast<const void*>(hookCheckTransitionGate),   MODULE_SORA_MELEE);
    api->sySimpleHookRel(ADDR_CHECK_TRANSITION_BUF,     reinterpret_cast<const void*>(hookCheckTransitionBuf),    MODULE_SORA_MELEE);

#if ENABLE_FASTFALL_PREMOVE
    api->sySimpleHookRel(ADDR_PROCESS_UPDATE_PRE_KIN,   reinterpret_cast<const void*>(hookProcessUpdatePreKinetic), MODULE_SORA_MELEE);
#endif
#if ENABLE_ISSUE3_EDGE_WD
    api->sySimpleHookRel(ADDR_MAP_CORRECTION_POST_SIT,  reinterpret_cast<const void*>(hookMapCorrectionPostSit),  MODULE_SORA_MELEE);
#endif
#if ENABLE_AIRDODGE_ITEM_OPTION_A
    api->sySimpleHookRel(ADDR_STATUS_FIXPOS_CHANGED,    reinterpret_cast<const void*>(hookStatusFixPosChanged),   MODULE_SORA_MELEE);
#endif

    OSReport("[PPlusPhysics] Registered hooks on sora_melee (tier=%d)\n", PHYSICS_TIER);
}

} // namespace PPlusPhysics

// ============================================================================
// C++ Hook Handlers
// ============================================================================

extern "C" {

// ----------------------------------------------------------------------------
// 1. Pre-execStatus transition pass (0x8070F7D4)
//    Runs JumpSquat -> Jump and allowlisted pre-movement transitions before
//    kinetic integration and posture movement.
//    Returns 1 to jump to 0x8070F818 (Tier 3 grounded Frame-0 hold), else 0.
// ----------------------------------------------------------------------------
u32 ppOnPreExecStatus(void* stageObj, void* acc) {
    using namespace PPlusPhysics;

    // Fighters only (never touch Weapons or BaseItems sharing StageObject::processUpdate)
    if (stageObjectGetKind(stageObj) != 0) {
        return 0;
    }

    u8* sched = taskSchedulerGetInstance();
    if (!sched) {
        return 0;
    }

    // Temporarily bracket gfTaskScheduler->unk0_2 (+0x01) from Process_Update (3)
    // to Process_FixPosition (6) so changeStatusRequest / changeMotionRequest
    // commit synchronously instead of deferring to FixPosition.
    const u8 savedProcType = sched[1];
    sched[1] = 6;
    g_preMoveMode = PREMOVE_PRE_EXEC;

    u8* statusMod = modStatus(acc);
    const u32 prevStatus = statusGetKind(statusMod);

    // CliffWait (0x75) transitions run post-execStatus @ 0x8070F7F8 (Mode 2)
    // so CliffWait::execStatus can set RA-Bit[17]/[18] first.
    if (prevStatus != ST_CLIFF_WAIT) {
        if (prevStatus == ST_JUMP_SQUAT) {
            u8* motionMod = modMotion(acc);
            // Null guard on m_anmObjChrRes (matches 0x80729E60)
            if (ptrAt(motionMod, 0x3C) != 0) {
                const float slowRate  = slowGetRate(modSlow(acc));
                const float curFrame  = *reinterpret_cast<float*>(motionMod + 0x40);
                const float animRate  = *reinterpret_cast<float*>(motionMod + 0x4C);
                const float nextFrame = curFrame + animRate * slowRate;
                const float endFrame  = motionGetEndFrame(motionMod);

                if (nextFrame >= endFrame) {
                    // Run Frame-JS PSA script (short-hop check @ 0x80546B98)
                    const u16 mask29 = 29;
                    animCmdInterpret(modAnimCmd(acc), 1.0f, acc, &mask29);

                    // Enter Jump (0x0B) synchronously; recursive checkTransition
                    // chains immediately into EscapeAir (0x21) on Frame-JS Shield.
                    statusChangeRequest(statusMod, ST_JUMP, acc);
                }
            }
        } else {
            // Allowlisted movement transitions (filtered by hookCheckTransitionGate)
            statusCheckTransition(statusMod, acc);
        }
    }

    u32 skipToF818 = 0;

    if (statusChangedThisFrame(statusMod) != 0) {
        const u32 currStatus = statusGetKind(statusMod);

        if (currStatus == ST_ESCAPE_AIR && prevStatus != ST_ESCAPE_AIR) {
            // Ensure prior downward stick input cannot drop through soft platforms
            groundSetPassableCheck(modGround(acc), 1, 0);
        }
#if ENABLE_GROUND_PREMOVE
        else if (currStatus == ST_RUN ||
                 currStatus == ST_RUN_BRAKE ||
                 currStatus == ST_TURN_RUN ||
                 currStatus == ST_SQUAT) {
            // Hold Frame-0 anim = 0.0 and skip execStatus for Run/RunBrake/TurnRun/Squat
            // while letting kinetic.updateEnergy + updatePosture apply Frame-0 movement.
            // (Walk 0x01 intentionally runs execStatus + motion.updateFrame for TransN speed.)
            holdFrame0AnimAndClearMtx(acc);
            skipToF818 = 1;
        }
#endif
    }

    g_preMoveMode = PREMOVE_OFF;
    sched[1] = savedProcType;
    return skipToF818;
}

// ----------------------------------------------------------------------------
// 2. Post-execStatus pass (0x8070F7F8)
//    - Runs CliffWait -> Fall / DamageFall (Mode 2) after CliffWait::execStatus.
//    - Applies unified Frame-0 anim = 0.0 hold + model->clearSetUpMtx() for
//      all pre-movement airborne states (Jump, JumpAerial, Fly, EscapeAir,
//      and WallJump on Tier 2+).
//    Returns 1 to skip motion.updateFrame(1.0) and jump to 0x8070F818, else 0.
// ----------------------------------------------------------------------------
u32 ppOnPostExecStatus(void* stageObj, void* acc) {
    using namespace PPlusPhysics;

    if (stageObjectGetKind(stageObj) != 0) {
        return 0;
    }

    u8* statusMod = modStatus(acc);
    const u32 currStatus = statusGetKind(statusMod);

    if (currStatus == ST_CLIFF_WAIT) {
        u8* sched = taskSchedulerGetInstance();
        if (sched) {
            const u8 savedProcType = sched[1];
            sched[1] = 6;
            g_preMoveMode = PREMOVE_CLIFF_ONLY;
            statusCheckTransition(statusMod, acc);
            g_preMoveMode = PREMOVE_OFF;
            sched[1] = savedProcType;
        }
        return 0;
    }

    if (statusChangedThisFrame(statusMod) == 0) {
        return 0;
    }

    const bool holdAirF0 =
        (currStatus == ST_JUMP) ||
        (currStatus == ST_JUMP_AERIAL) ||
        (currStatus == ST_FLY) ||
        (currStatus == ST_ESCAPE_AIR)
#if ENABLE_WALLJUMP_PREMOVE
        || (currStatus == ST_WALL_JUMP)
#endif
        ;

    if (holdAirF0) {
        holdFrame0AnimAndClearMtx(acc);
        return 1;
    }

    return 0;
}

#if ENABLE_FASTFALL_PREMOVE
// ----------------------------------------------------------------------------
// 3. Pre-kinetic native Fastfall (0x8070F818, Tiers 2 & 3)
//    Evaluates fastfall conditions right after motion.updateFrame and before
//    kinetic.updateEnergy so fastfall applies cleanly on Frame 0 without any
//    retroactive FixPosition teleport or recursive processFixPosition call.
// ----------------------------------------------------------------------------
void ppOnPreKineticFastfall(void* stageObj, void* acc) {
    using namespace PPlusPhysics;

    if (stageObjectGetKind(stageObj) != 0) {
        return;
    }

    if (situationGetKind(modSituation(acc)) != SIT_AIR) {
        return;
    }

    const u32 currStatus = statusGetKind(modStatus(acc));
    const bool eligible =
        (currStatus >= ST_JUMP && currStatus <= ST_FALL_SPEC) ||
        (currStatus == ST_ATTACK_AIR);
    // DamageFall (0x49 / Tumble) is explicitly excluded.
    if (!eligible) {
        return;
    }

    // AttackAir (0x33): require frame >= 1.0 (matches Misc.asm 0x805452C0)
    if (currStatus == ST_ATTACK_AIR) {
        const float curFrame = *reinterpret_cast<float*>(modMotion(acc) + 0x40);
        if (curFrame < 1.0f) {
            return;
        }
    }

    u8* workMod = modWork(acc);
    if (workIsFlag(workMod, WORK_RA_BIT_2) != 0) {
        return;
    }

    const u16 prevAction = ftStatusGetPrevAction(acc);

    // Ledge-drop / ground-drop Frame-0 fastfall guard (matches Physics.asm 0x80867F5C)
    if (currStatus == ST_FALL) {
        const bool fromLedgeOrGround =
            (prevAction == ST_CLIFF_WAIT) ||
            (prevAction < ST_JUMP) ||
            (prevAction >= ST_SQUAT && prevAction <= 0x1D);
        if (fromLedgeOrGround && workGetInt(workMod, WORK_RA_BASIC_10) < 1) {
            return;
        }
    }

    // Verify gravity kinetic energy is enabled and unpaused (Req 0x2716 @ 0x8085E1E0)
    u8* kinMod = modKinetic(acc);
    u8* gravEnergy = kineticGetEnergy(kinMod, KIN_ENERGY_GRAVITY);
    if (!gravEnergy) {
        return;
    }
    if ((gravEnergy[5] & 0x80) == 0 || gravEnergy[6] == 1) {
        return;
    }

    u8* ctrlMod = modController(acc);
    // Reject if C-Stick trigger occurred (button 0xF mask 0x0100, Misc.asm 0x805452C0)
    if ((controllerGetTrigger(ctrlMod) & 0x0100u) != 0) {
        return;
    }

    const float stickThresh = valueGetConstFloat(acc, 3167);
    float stickY = controllerGetStickY(ctrlMod);

    // Honor ButtonPresses.asm:483: suppress platform-drop C-stick aerial fastfall
    if (currStatus == ST_ATTACK_AIR && prevAction == ST_PASS) {
        const u32 heldButtons = *reinterpret_cast<u32*>(ctrlMod + 0x74);
        if ((heldButtons & 0x0100u) != 0) {
            stickY = 0.0f;
        }
    }

    if (stickY > stickThresh) {
        return;
    }

    const int maxFlick = valueGetConstInt(acc, 23039);
    const int flickY = static_cast<int>(controllerGetFlickY(ctrlMod) & 0xFFu);
    if (flickY >= maxFlick) {
        return;
    }

    // Require downward net velocity (sumSpeed.y < 0.0)
    if (kineticGetSumSpeedY(kinMod, 1) >= 0.0f) {
        return;
    }

    workOnFlag(workMod, WORK_RA_BIT_2);
}
#endif

#if ENABLE_ISSUE3_EDGE_WD
// ----------------------------------------------------------------------------
// 4. Issue #3 Edge-Wavedash-Back Floor Snap (0x8070FE68)
//    Matches Melee 1.02's mpLineIntersectionH 0.1-unit ledge-edge grace window
//    for frame-perfect downward diagonal wavedashes back off a ledge:
//      - Frame-perfect downward edge wavedash -> clamps cleanly to ledge edge
//        in LandingFallSpecial (0x19) and slides offstage in Fall (0x0E).
//      - Pure horizontal (vy == 0.0) and 1-frame-late (AIS[0x10] > 1) edge
//        wavedashes stay airborne and SD just like Melee 1.02.
//      - Zero Refresh ECB Diamond, zero bla 0x012660.
// ----------------------------------------------------------------------------
void ppOnPostMapCorrection(void* stageObj, void* acc) {
    using namespace PPlusPhysics;

    if (stageObjectGetKind(stageObj) != 0) {
        return;
    }
    if (isAlloy(fighterGetCharId(stageObj))) {
        return;
    }

    u8* statusMod = modStatus(acc);
    if (statusChangedThisFrame(statusMod) == 0) {
        return;
    }
    if (statusGetKind(statusMod) != ST_ESCAPE_AIR) {
        return;
    }
    if (ftStatusGetPrevAction(acc) != ST_JUMP) {
        return;
    }

    u8* sitMod = modSituation(acc);
    if (situationGetKind(sitMod) != SIT_AIR) {
        return;
    }

    // Memory.asm:136 already incremented AIS[0x10] (framesAirborne) from 0 -> 1
    // during ground.update(). Checking == 1 strictly isolates frame-perfect
    // JumpSquat -> Jump -> EscapeAir wavedashes and rejects 1-frame-late inputs.
    u32* ais = getFighterAIS(acc);
    if (!ais || ais[4] != 1u) {
        return;
    }

    // EscapeAir directional velocity energy (+0x4C in ftKineticModuleImpl,
    // verified in Physics.asm:451/537 and live Dolphin RAM).
    u8* stopEnergy = ptrAt(modKinetic(acc), 0x4C);
    if (!stopEnergy) {
        return;
    }
    const float vx = *reinterpret_cast<float*>(stopEnergy + 0x08);
    const float vy = *reinterpret_cast<float*>(stopEnergy + 0x0C);
    if (vy >= -0.001f) {
        // Horizontal (including sin(pi) float epsilon ~ -2.4e-7) or upward air-dodge
        // stays airborne (matches Melee 1.02 mplib.c:1502 ABS(dby) < 0.0001).
        return;
    }

    u8* groundMod = modGround(acc);
    u8* g28 = ptrAt(groundMod, 0x28);
    if (!g28) return;
    u8* collStatus = ptrAt(g28, 0x10);
    if (!collStatus) return;
    u8* prevDiamond = ptrAt(collStatus, 0x5C);
    if (!prevDiamond) return;

    const float prevBx = *reinterpret_cast<float*>(prevDiamond + 0x14);
    const float prevBy = *reinterpret_cast<float*>(prevDiamond + 0x18);
    const float rayDy  = (vy < -0.25f ? vy : -0.25f) - 0.10f;

    Vec2f start   = { prevBx, prevBy + 0.05f };
    Vec2f delta   = { 0.0f, rayDy };
    Vec3f hitPos  = { 0.0f, 0.0f, 0.0f };
    Vec3f hitNorm = { 0.0f, 0.0f, 0.0f };

    bool hit = (stageRayCheck(&start, &delta, &hitPos, &hitNorm) != 0) && (hitNorm.y > 0.5f);
    if (!hit && vx != 0.0f) {
        // 0.1-unit inward grace ray (matches Melee mplib.c:1508 for exact-vertex / moving-plat edge)
        start.x = prevBx + (vx < 0.0f ? 0.1f : -0.1f);
        hit = (stageRayCheck(&start, &delta, &hitPos, &hitNorm) != 0) && (hitNorm.y > 0.5f);
    }
    if (!hit) {
        return;
    }

    // 1. Save prevDiamond payload (grCollShapeRhombus = 60 bytes; 16 u32 = 64 bytes)
    u32 savedDiamond[16];
    collShapeCopy(savedDiamond, prevDiamond, prevDiamond);

    // 2. Place fighter slightly below the floor line (hitPos.y - 0.05) so the swept
    //    prevDiamond -> curDiamond segment unconditionally crosses the floor surface
    //    regardless of raycast float rounding; groundCorrect() then snaps cleanly to
    //    hitPos.y + 0.01. Zero vertical EscapeAir speed while keeping decayed Melee vx.
    u8* postureMod = modPosture(acc);
    *reinterpret_cast<float*>(postureMod + 0x0C) = hitPos.x;
    *reinterpret_cast<float*>(postureMod + 0x10) = hitPos.y - 0.05f;
    *reinterpret_cast<float*>(stopEnergy + 0x0C) = 0.0f;

    // 3. Rebuild curDiamond at raw contact position with AIS[0x10] = 0
    ais[4] = 0u;
    groundUpdate(groundMod, 0);

    // 4. Restore prevDiamond, clear collision cached bit, and run testCollision
    collShapeCopy(prevDiamond, savedDiamond, prevDiamond);
    collStatus[0x73] &= static_cast<u8>(~0x04u);
    collStatusTestCollision(collStatus);

    // 5. Run native ground.correct() (snaps y -> hitPos.y + 0.01) & situation.update()
    groundCorrect(groundMod);
    situationUpdate(sitMod);

    // 6. Leave fighter cleanly grounded (Brawl's own 0x8070FE68+ runs updateNodeSRT
    //    and area.update, then Process_FixPosition transitions to LandingFallSpecial).
    ais[4] = 0u;
    ais[5] = 1u;
}
#endif

#if ENABLE_AIRDODGE_ITEM_OPTION_A
// ----------------------------------------------------------------------------
// 5. Air-Dodge Item Grab Option A (0x80780248)
//    Pre-movement EscapeAir runs Stack 9's Pickup Item synchronously on entry
//    against Frame -1 contacts (P_prev). Once MapCorrection + gfAreaManager
//    refresh contacts to Frame 0 post-movement (P_0), Brawl normally skips
//    interpretCmd(mask=29) because m_changedThisFrame != 0.
//    When ALL guards pass (Fighter, EscapeAir, Air, !isStop, !LA-Bit[4], and
//    RA-Basic[0] == 1), reset RA-Basic[0] = 0 and return 0 so Brawl runs
//    interpretCmd(1.0, mask=29) natively against P_0 contacts.
//    Zero bla 0x012660, zero Area #7 box mutation, zero same-frame drop bug.
// ----------------------------------------------------------------------------
u32 ppOnStatusFixPosChanged(void* statusMod, void* acc) {
    using namespace PPlusPhysics;

    void* stageObj = ptrAt(acc, 0x08);
    if (!stageObj || stageObjectGetKind(stageObj) != 0) {
        return 1;
    }
    if (statusGetKind(statusMod) != ST_ESCAPE_AIR) {
        return 1;
    }
    if (situationGetKind(modSituation(acc)) != SIT_AIR) {
        return 1;
    }
    if (stopIsStop(modStop(acc)) != 0) {
        return 1;
    }

    u8* workMod = modWork(acc);
    // CRITICAL: if LA-Bit[4] is set, fighter already caught an item at P_prev.
    // Re-running Stack 9 would enter 0x80FADBB4 (item throw/drop) on the same frame!
    if (workIsFlag(workMod, WORK_LA_BIT_4) != 0) {
        return 1;
    }
    // Only allow the single Frame-0 P_0 check right after P_prev incremented RA-Basic[0] to 1.
    if (workGetInt(workMod, WORK_RA_BASIC_0) != 1) {
        return 1;
    }

    workSetInt(workMod, 0, WORK_RA_BASIC_0);
    return 0;
}
#endif

} // extern "C"
