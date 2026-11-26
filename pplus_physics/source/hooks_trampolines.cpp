#include "physics_hooks.hpp"

// ============================================================================
// PPC Assembly Trampolines for sySimpleHookRel (Syringe Core v0.6.0)
// ============================================================================
// Why custom trampolines instead of syInlineHookRel:
//   Stock Project+ 3.2.1's sy_core.rel v0.6.0 has an inline-hook bug at
//   0x817C9D74..0x817C9DB0 that swaps r0 and LR on return and does not
//   preserve FPRs/CR/CTR/XER. sySimpleHookRel writes a single clean branch
//   with zero wrapper overhead.
//
// ABI guarantees verified in Project+ 3.2.1 RAM at all 7 hook sites:
//   - r12 and CTR are dead at every hook site and return target.
//   - At all 5 C++-calling sites, no volatile GPRs/FPRs are live across the
//     hooked instruction (each sits immediately after a bctrl or function
//     branch boundary), and C++ functions compiled by MWCC strictly preserve
//     all non-volatile GPRs (r14-r31), FPRs (f14-f31), and CR2-CR4.
//   - Our own LR is saved at 0x08(r1) inside our freshly allocated 0x10-byte
//     stack frame (never touching the caller's LR slot at old_sp + 4).
//   - Hot-path transition hooks (0x8077F194, 0x8077F23C) run pure assembly
//     with zero stack frame and touch only r12 and cr0 on the common path.
// ============================================================================

extern "C" {

// ----------------------------------------------------------------------------
// 0x8070F7D4: StageObject::processUpdate (pre-execStatus)
// Original instruction: cmpwi r31, 0
// Live: r28 = StageObject*, r29 = soModuleAccesser*, r31 = slowSkip
// ----------------------------------------------------------------------------
asm void hookProcessUpdatePreExec() {
    nofralloc
    cmpwi   r31, 0
    bne-    ret_normal

    stwu    r1, -0x10(r1)
    mflr    r0
    stw     r0, 0x08(r1)
    mr      r3, r28
    mr      r4, r29
    bl      ppOnPreExecStatus
    lwz     r0, 0x08(r1)
    mtlr    r0
    addi    r1, r1, 0x10

    cmpwi   r3, 0
    bne-    ret_skip_to_f818

ret_normal:
    cmpwi   r31, 0
    lis     r12, 0x8070
    ori     r12, r12, 0xF7D8
    mtctr   r12
    bctr

ret_skip_to_f818:
    lis     r12, 0x8070
    ori     r12, r12, 0xF818
    mtctr   r12
    bctr
}

// ----------------------------------------------------------------------------
// 0x8070F7F8: StageObject::processUpdate (post-execStatus)
// Original instruction: lwz r4, 216(r29)
// Live: r28 = StageObject*, r29 = soModuleAccesser*, r31 = slowSkip
// ----------------------------------------------------------------------------
asm void hookProcessUpdatePostExec() {
    nofralloc
    cmpwi   r31, 0
    bne-    ret_normal

    stwu    r1, -0x10(r1)
    mflr    r0
    stw     r0, 0x08(r1)
    mr      r3, r28
    mr      r4, r29
    bl      ppOnPostExecStatus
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

#if ENABLE_FASTFALL_PREMOVE
// ----------------------------------------------------------------------------
// 0x8070F818: StageObject::processUpdate (post-motion, pre-kinetic Fastfall)
// Original instruction: cmpwi r31, 0
// Live: r28 = StageObject*, r29 = soModuleAccesser*, r31 = slowSkip
// ----------------------------------------------------------------------------
asm void hookProcessUpdatePreKinetic() {
    nofralloc
    cmpwi   r31, 0
    bne-    ret_normal

    stwu    r1, -0x10(r1)
    mflr    r0
    stw     r0, 0x08(r1)
    mr      r3, r28
    mr      r4, r29
    bl      ppOnPreKineticFastfall
    lwz     r0, 0x08(r1)
    mtlr    r0
    addi    r1, r1, 0x10

ret_normal:
    cmpwi   r31, 0
    lis     r12, 0x8070
    ori     r12, r12, 0xF81C
    mtctr   r12
    bctr
}
#endif

#if ENABLE_ISSUE3_EDGE_WD
// ----------------------------------------------------------------------------
// 0x8070FE68: StageObject::processMapCorrection (post situation.update)
// Original instruction: lwz r12, 60(r29)
// Live: r29 = StageObject*, r30 = soModuleAccesser*, r31 = slowActive (1 == active)
// NOTE: r12 MUST hold *(u32*)(r29 + 60) on entry to 0x8070FE6C!
// ----------------------------------------------------------------------------
asm void hookMapCorrectionPostSit() {
    nofralloc
    cmplwi  r31, 1
    bne-    ret_normal

    stwu    r1, -0x10(r1)
    mflr    r0
    stw     r0, 0x08(r1)
    mr      r3, r29
    mr      r4, r30
    bl      ppOnPostMapCorrection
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
#endif

// ----------------------------------------------------------------------------
// 0x8077F194: soStatusModuleImpl::checkTransition allowlist gate
// Original instruction: cmpwi r4, -1
// Live: r4 = candidate target status, r30 = soStatusModuleImpl*, r31 = soModuleAccesser*
// Hot path (g_preMoveMode == 0): 4 instructions, zero stack, only r12/cr0 touched.
// ----------------------------------------------------------------------------
asm void hookCheckTransitionGate() {
    nofralloc
    lis     r12, g_preMoveMode@ha
    lbz     r12, g_preMoveMode@l(r12)
    cmpwi   r12, 0
    beq+    allow_normal

    cmpwi   r12, 1
    bne-    check_cliff_only

    // Mode 1: Allowlisted pure locomotion targets
    cmpwi   r4, 0x0C // JumpAerial
    beq-    allow_normal
    cmpwi   r4, 0x0D // Fly
    beq-    allow_normal
    cmpwi   r4, 0x21 // EscapeAir
    beq-    allow_normal
#if ENABLE_WALLJUMP_PREMOVE
    cmpwi   r4, 0x67 // WallJump
    beq-    allow_normal
#endif
#if ENABLE_GROUND_PREMOVE
    // Dash (0x03), Turn (0x06), TurnDash (0x07) stay in FixPosition to match
    // Melee 1.02's Frame-0 zero-velocity Dash deferral.
    cmpwi   r4, 0x01 // Walk
    beq-    allow_normal
    cmpwi   r4, 0x04 // Run
    beq-    allow_normal
    cmpwi   r4, 0x05 // RunBrake
    beq-    allow_normal
    cmpwi   r4, 0x08 // TurnRun
    beq-    allow_normal
    cmpwi   r4, 0x11 // Squat
    beq-    allow_normal
#endif
    b       reject_transition

check_cliff_only:
    // Mode 2: CliffWait (0x75) -> Fall (0x0E) / DamageFall (0x49) ONLY
    cmpwi   r4, 0x0E
    beq-    verify_cliff_src
    cmpwi   r4, 0x49
    bne+    reject_transition
verify_cliff_src:
    lwz     r12, 0x34(r30) // current status kind
    cmpwi   r12, 0x75
    beq-    allow_normal

reject_transition:
    // Abort pre-movement checkTransition so higher-priority attacks/specials/grabs/
    // shield/Z-air/AGT are never stolen by lower-priority movement and run cleanly
    // in Process_FixPosition.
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

// ----------------------------------------------------------------------------
// 0x8077F23C: soStatusModuleImpl::checkTransition input-buffer skip
// Original instruction: cmpwi r3, 0
// Live: r3 = transition input log count
// ----------------------------------------------------------------------------
asm void hookCheckTransitionBuf() {
    nofralloc
    lis     r12, g_preMoveMode@ha
    lbz     r12, g_preMoveMode@l(r12)
    cmpwi   r12, 0
    beq+    normal_buf
    li      r3, 0 // Defer buffered transitions to Process_FixPosition
normal_buf:
    cmpwi   r3, 0
    lis     r12, 0x8077
    ori     r12, r12, 0xF240
    mtctr   r12
    bctr
}

#if ENABLE_AIRDODGE_ITEM_OPTION_A
// ----------------------------------------------------------------------------
// 0x80780248: soStatusModuleImpl::processFixPosition (Air-Dodge Item Grab Option A)
// Original instruction: lbz r0, 124(r30)
// Live: r30 = soStatusModuleImpl*, r31 = soModuleAccesser*
// Fast path: when m_changedThisFrame == 0 (99% of frames), skips C++ completely.
// ----------------------------------------------------------------------------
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
    bl      ppOnStatusFixPosChanged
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
#endif

} // extern "C"
