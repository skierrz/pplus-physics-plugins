#pragma once

#include <types.h>

class gfModuleInfo;

namespace Syringe {

// Matches stock Project+ 3.2.1 sy_core.rel v0.6.0 (verified in mem1.bin @ 0x817C9554..0x817C9650):
// Version stores three 32-bit ints (12 bytes total), NOT v0.6.1's three chars.
struct Version {
    int major;
    int minor;
    int revision;
};

// Exact 64-byte PluginMeta read by sy_core.rel v0.6.0 Plugin::loadPlugin:
//   +0x00: NAME[20]
//   +0x14: AUTHOR[20]
//   +0x28: VERSION (12 bytes)
//   +0x34: SY_VERSION (12 bytes, compared against "0.6.0")
struct PluginMeta {
    char NAME[20];
    char AUTHOR[20];
    Version VERSION;
    Version SY_VERSION;
};

} // namespace Syringe

namespace SyringeCore {

typedef void (*ModuleLoadCB)(gfModuleInfo* info);

// Exact CoreApi vtable shipped in stock Project+ 3.2.1 sy_core.rel v0.6.0
// (verified in mem1.bin @ 0x817CA440, slots +0x08..+0x20).
//
// IMPORTANT: Always prefer sySimpleHook / sySimpleHookRel over syInlineHook in v0.6.0!
// Live sy_core.rel v0.6.0's syInlineHook wrapper (0x817C9D74..0x817C9DB0) swaps r0 and LR
// on return and does not preserve FPRs/CR/CTR/XER. sySimpleHookRel writes a single clean
// branch at module load time with zero wrapper side effects.
class CoreApi {
public:
    virtual void syInlineHook(const u32 address, const void* replacement) = 0;
    virtual void syInlineHookRel(const u32 offsetOrAddr, const void* replacement, int moduleId) = 0;
    virtual void sySimpleHook(const u32 address, const void* replacement) = 0;
    virtual void sySimpleHookRel(const u32 offsetOrAddr, const void* replacement, int moduleId) = 0;
    virtual void syReplaceFunc(const u32 address, const void* replacement, void** original) = 0;
    virtual void syReplaceFuncRel(const u32 offsetOrAddr, const void* replacement, void** original, int moduleId) = 0;
    virtual void moduleLoadEventSubscribe(ModuleLoadCB cb) = 0;
};

} // namespace SyringeCore
