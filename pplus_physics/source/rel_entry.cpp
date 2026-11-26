#include <OS/OSError.h>
#include "syringe_v060.hpp"

#ifndef PHYSICS_TIER
#define PHYSICS_TIER 0
#endif

#if PHYSICS_TIER > 0
#include "physics_hooks.hpp"
#endif

namespace PPlusPhysics {

static Syringe::PluginMeta s_meta = {
#if PHYSICS_TIER == 0
    "PPlusPhysicsSmoke",
#elif PHYSICS_TIER == 1
    "PPlusAirborneFix",
#elif PHYSICS_TIER == 2
    "PPlusCleanEngine",
#elif PHYSICS_TIER == 3
    "PPlusMeleeGround",
#else
#error "Unknown PHYSICS_TIER"
#endif
    "skier",
    { 1, 0, 0 },
    { 0, 6, 0 } // Must match stock Project+ 3.2.1 sy_core.rel v0.6.0
};

} // namespace PPlusPhysics

extern "C" {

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

    OSReport("[PPlusPhysics] Loading %s v%d.%d.%d (tier=%d, api=%p)\n",
             PPlusPhysics::s_meta.NAME,
             PPlusPhysics::s_meta.VERSION.major,
             PPlusPhysics::s_meta.VERSION.minor,
             PPlusPhysics::s_meta.VERSION.revision,
             PHYSICS_TIER,
             api);

#if PHYSICS_TIER > 0
    PPlusPhysics::registerHooks(api);
#endif

    return &PPlusPhysics::s_meta;
}

void _epilog() {
    for (PFN_voidfunc* dtor = _dtors; *dtor; ++dtor) {
        (*dtor)();
    }
}

void _unresolved() {
}

} // extern "C"
