#pragma once

#include <types.h>
#include "syringe_v060.hpp"
#include "physics_config.hpp"

namespace PPlusPhysics {

// Registers all sora_melee.rel hooks via Syringe CoreApi::sySimpleHookRel.
void registerHooks(SyringeCore::CoreApi* api);

} // namespace PPlusPhysics

extern "C" {

// Active pre-movement pass mode (0 = off, 1 = pre-execStatus, 2 = CliffWait post-execStatus).
// Lives cleanly in this plugin's .bss (Heap 60) with zero writes to Brawl structures.
extern u8 g_preMoveMode;

// C++ hook handlers invoked from PPC assembly trampolines
u32  ppOnPreExecStatus(void* stageObj, void* moduleAccesser);
u32  ppOnPostExecStatus(void* stageObj, void* moduleAccesser);
#if ENABLE_FASTFALL_PREMOVE
void ppOnPreKineticFastfall(void* stageObj, void* moduleAccesser);
#endif
#if ENABLE_ISSUE3_EDGE_WD
void ppOnPostMapCorrection(void* stageObj, void* moduleAccesser);
#endif
#if ENABLE_AIRDODGE_ITEM_OPTION_A
u32  ppOnStatusFixPosChanged(void* statusMod, void* moduleAccesser);
#endif

// PPC assembly hook trampolines (targets of sySimpleHookRel)
void hookProcessUpdatePreExec();
void hookProcessUpdatePostExec();
#if ENABLE_FASTFALL_PREMOVE
void hookProcessUpdatePreKinetic();
#endif
#if ENABLE_ISSUE3_EDGE_WD
void hookMapCorrectionPostSit();
#endif
void hookCheckTransitionGate();
void hookCheckTransitionBuf();
#if ENABLE_AIRDODGE_ITEM_OPTION_A
void hookStatusFixPosChanged();
#endif

} // extern "C"
