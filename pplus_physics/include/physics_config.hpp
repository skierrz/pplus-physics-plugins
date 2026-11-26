#pragma once

#include <types.h>

// ============================================================================
// Project+ 3.2.1 Physics Plugin Tier Configuration
// ============================================================================
//   PHYSICS_TIER == 1 (PPlusAirborneFix.rel, rel_id 0x5011):
//     - Pre-movement airborne transitions: JumpSquat -> Jump (0x0B),
//       JumpAerial (0x0C), Fly (0x0D), EscapeAir (0x21),
//       CliffWait (0x75) -> Fall (0x0E) / DamageFall (0x49).
//     - Unified Frame-0 anim = 0.0 hold for all pre-movement airborne states.
//     - Issue #3 edge-wavedash-back snap (0x8070FE68).
//     - Air-Dodge Item Grab Option A (P_prev + P_0 at 0x80780248).
//     - Leaves Fastfall, WallJump, and ALL grounded movement on Base GCT A.
//
//   PHYSICS_TIER == 2 (PPlusCleanEngine.rel, rel_id 0x5012):
//     - Everything in Tier 1, PLUS native pre-movement Fastfall (0x8070F818)
//       and pre-movement WallJump (0x67).
//     - Leaves ALL grounded movement 100% untouched (paired with Base GCT B).
//
//   PHYSICS_TIER == 3 (PPlusMeleeGround.rel, rel_id 0x5013):
//     - Everything in Tier 2, PLUS pre-movement grounded locomotion:
//       Walk (0x01), Run (0x04), RunBrake (0x05), TurnRun (0x08), Squat (0x11).
//     - Keeps Dash (0x03), Turn (0x06), TurnDash (0x07) in Process_FixPosition
//       to preserve Melee 1.02's Frame-0 zero-velocity Dash deferral.
//     - Shares the exact same Base GCT B as Tier 2.
// ============================================================================

#ifndef PHYSICS_TIER
#define PHYSICS_TIER 1
#endif

#define ENABLE_AIRBORNE_PREMOVE       (PHYSICS_TIER >= 1)
#define ENABLE_ISSUE3_EDGE_WD         (PHYSICS_TIER >= 1)
#define ENABLE_AIRDODGE_ITEM_OPTION_A (PHYSICS_TIER >= 1)
#define ENABLE_FASTFALL_PREMOVE       (PHYSICS_TIER >= 2)
#define ENABLE_WALLJUMP_PREMOVE       (PHYSICS_TIER >= 2)
#define ENABLE_GROUND_PREMOVE         (PHYSICS_TIER >= 3)

namespace PPlusPhysics {

// Brawl module ID for sora_melee.rel (verified in mem1.bin @ 0x805BC104)
static const int MODULE_SORA_MELEE = 27;

// Hook addresses inside sora_melee.rel (all verified unhooked in Stock P+ 3.2.1 mem1.bin)
static const u32 ADDR_PROCESS_UPDATE_PRE_EXEC  = 0x8070F7D4; // StageObject::processUpdate (cmpwi r31, 0)
static const u32 ADDR_PROCESS_UPDATE_POST_EXEC = 0x8070F7F8; // StageObject::processUpdate (lwz r4, 216(r29))
static const u32 ADDR_PROCESS_UPDATE_PRE_KIN   = 0x8070F818; // StageObject::processUpdate (cmpwi r31, 0)
static const u32 ADDR_MAP_CORRECTION_POST_SIT  = 0x8070FE68; // StageObject::processMapCorrection (lwz r12, 60(r29))
static const u32 ADDR_CHECK_TRANSITION_GATE    = 0x8077F194; // soStatusModuleImpl::checkTransition (cmpwi r4, -1)
static const u32 ADDR_CHECK_TRANSITION_BUF     = 0x8077F23C; // soStatusModuleImpl::checkTransition (cmpwi r3, 0)
static const u32 ADDR_STATUS_FIXPOS_CHANGED    = 0x80780248; // soStatusModuleImpl::processFixPosition (lbz r0, 124(r30))

// Verified Brawl function addresses (mem1.bin / RSBE01 rev 2)
static const u32 FN_TASK_SCHEDULER_GET_INSTANCE = 0x8002E30C; // gfTaskScheduler::getInstance()
static const u32 FN_COLL_STATUS_TEST_COLLISION  = 0x80134CA0; // grCollStatus::testCollision(grCollStatus*)
static const u32 FN_VALUE_GET_CONST_FLOAT       = 0x80796C6C; // soValueAccesser::getConstantFloat(...)
static const u32 FN_VALUE_GET_CONST_INT         = 0x80796D4C; // soValueAccesser::getConstantInt(...)
static const u32 FN_ST_RAY_CHECK                = 0x809326D8; // stRayCheck(start, delta, hitPos, hitNorm, ...)

// Common fighter status IDs
enum StatusKind {
    ST_WALK        = 0x01,
    ST_RUN         = 0x04,
    ST_RUN_BRAKE   = 0x05,
    ST_TURN_RUN    = 0x08,
    ST_JUMP_SQUAT  = 0x0A,
    ST_JUMP        = 0x0B,
    ST_JUMP_AERIAL = 0x0C,
    ST_FLY         = 0x0D,
    ST_FALL        = 0x0E,
    ST_FALL_AERIAL = 0x0F,
    ST_FALL_SPEC   = 0x10,
    ST_SQUAT       = 0x11,
    ST_ESCAPE_AIR  = 0x21,
    ST_ATTACK_AIR  = 0x33,
    ST_DAMAGE_FALL = 0x49,
    ST_WALL_JUMP   = 0x67,
    ST_PASS        = 0x72,
    ST_CLIFF_WAIT  = 0x75
};

enum SituationKind {
    SIT_GROUND = 0,
    SIT_CLIFF  = 1,
    SIT_AIR    = 2
};

// Work variable IDs (verified in mem1.bin)
static const u32 WORK_LA_BIT_4    = 0x12000004; // Air-dodge item pickup latched bit (0x80FADA10)
static const u32 WORK_RA_BASIC_0  = 0x20000000; // EscapeAir Stack 9 frame counter (0x80FB157C)
static const u32 WORK_RA_BASIC_10 = 0x2000000A; // Fall frame counter (Physics.asm @ 0x80871DF0)
static const u32 WORK_RA_BIT_2    = 0x22000002; // Fastfall active flag

// Kinetic energy IDs (ftKineticEnergyId)
static const int KIN_ENERGY_GRAVITY = 2;

// Pre-movement transition pass modes (stored in plugin .bss, zero Brawl memory squatting)
enum PreMoveMode {
    PREMOVE_OFF        = 0,
    PREMOVE_PRE_EXEC   = 1, // Mode 1: allowlisted movement transitions @ 0x8070F7D4
    PREMOVE_CLIFF_ONLY = 2  // Mode 2: CliffWait -> Fall / DamageFall @ 0x8070F7F8
};

} // namespace PPlusPhysics
