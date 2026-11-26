# Project+ 3.2.1 Physics Plugins (Syringe v0.6.0 C++)

Compartmentalized Syringe C++ `.rel` physics plugins for **Project+ 3.2.1** (`RSBE01`) that move core locomotion and landing/waveland timing ahead of Brawl's `Process_Update` movement pass, bringing wavelands, wavedashes, ledgedashes, fastfalls, and grounded responsiveness closer to Melee 1.02 without tangling `RSBE01.GCT`.

## Design Principles

- **Compartmentalized C++ `.rel` modules:** All new physics logic lives in readable, commented C++ under `/Project+/pf/PLUGINS/`, targeting stock Project+ 3.2.1's `sy_core.rel` v0.6.0.
- **Pure-deletion `Physics.asm` diffs (zero new ASM in GCT):** The paired Base GCTs only remove the specific Project+ 3.2.1 retroactive `Process_FixPosition` hack blocks replaced by each plugin. Removing the `.rel` cleanly falls back to Legacy 3.1.5 timing for those mechanics with zero crashes.
- **Zero Brawl memory squatting:** All runtime state (`g_preMoveMode`) lives in the plugin's own `.bss` inside Syringe Heap 60 (`0x817ba5a0`).
- **Pure engine scope:** Zero edits to fighter `.pac` / `.rel` files, `sy_core.rel`, or `COMMON2.PAC`. All Attacks, Specials, Projectiles, Items, Grabs, Shield, Pass, DJC, and Teeter remain in `Process_FixPosition`.

---

## Plugin Tiers

All 3 plugins compile from the single shared C++ source tree in `pplus_physics/` via `-DPHYSICS_TIER=1|2|3`.

| Plugin | REL ID | Size | Paired Base GCT | Scope |
|---|---:|---:|---|---|
| **`PPlusAirborneFix.rel`** (Plugin 1) | `0x5011` | 4,064 B | **Base GCT A** (`-365 / +0` lines) | Pre-movement `Jump (0x0B)`, `JumpAerial (0x0C)`, `Fly (0x0D)`, `EscapeAir (0x21)`, and `CliffWait -> Fall / DamageFall`; unified Frame-0 `anim = 0.0` hold; Issue #3 edge-wavedash-back snap (`0x8070FE68`); Air-Dodge Item Grab Option A (`0x80780248`). Leaves Fastfall, WallJump, and all grounded movement untouched. |
| **`PPlusCleanEngine.rel`** (Plugin 2) | `0x5012` | 5,040 B | **Base GCT B** (`-419 / +0` lines) | Everything in Plugin 1, plus native pre-kinetic **Fastfall** (`0x8070F818`) and pre-movement **WallJump (`0x67`)**. Leaves all grounded movement untouched. |
| **`PPlusMeleeGround.rel`** (Plugin 3) | `0x5013` | 5,168 B | **Base GCT B** (`-419 / +0` lines) | Everything in Plugin 2, plus pre-movement grounded `{Walk 0x01, Run 0x04, RunBrake 0x05, TurnRun 0x08, Squat 0x11}` while keeping `Dash (0x03)`, `Turn (0x06)`, and `TurnDash (0x07)` in `FixPosition` for Melee 1.02's exact Frame-0 zero-velocity Dash deferral. |

Plugins 2 and 3 share the **exact same Base GCT B**. Swapping between Legacy 3.1.5 timing, Plugin 2, and Plugin 3 only requires dragging `.rel` files in or out of `/Project+/pf/PLUGINS/`.

---

## Installation (Drop-In Release Bundles)

Download the `.zip` for the tier you want from the [Releases](../../releases) page:

1. Back up your existing `/Project+/RSBE01.GCT` and `/Project+/NETPLAY.GCT`.
2. Copy `Project+/RSBE01.GCT` and `Project+/NETPLAY.GCT` from the zip into `/Project+/`.
3. Copy `Project+/pf/PLUGINS/PPlus*.rel` from the zip into `/Project+/pf/PLUGINS/`.
   - **Important:** Keep only **one** `PPlus*.rel` physics plugin in `/Project+/pf/PLUGINS/` at a time.
4. **Knuckles BF NIL note:** Ground `Jump (0x0B)` holds `anim = 0.0` on Frame 0 (matching Melee 1.02 and Stock P+ 3.2.1). Knuckles' missing `SSC_APPLY`/`SSC_PARENT` flags on `FitKnuckles00.pac` / `FitKnucklesMotion.pac` are expected to be fixed at the character asset level rather than worked around in the engine.

---

## Technical Overview

### Syringe v0.6.0 ABI & Hook Sites (`sora_melee.rel`, module ID `27`)
Stock Project+ 3.2.1 ships `sy_core.rel` v0.6.0, where `Syringe::Version` is three 32-bit `int`s (12 bytes, `PluginMeta` = 64 bytes) and `syInlineHook` has an `r0`/`LR` swap bug (`0x817C9D74..0x817C9DB0`). These plugins target the exact v0.6.0 ABI (`pplus_physics/include/syringe_v060.hpp`) and use `CoreApi::sySimpleHookRel` with dedicated PPC assembly trampolines (`pplus_physics/source/hooks_trampolines.cpp`) across 7 verified hook sites:

| Address | Function | Purpose |
|---|---|---|
| `0x8070F7D4` | `StageObject::processUpdate` | Fighter-only pre-`execStatus` pass (`JumpSquat -> Jump`, allowlisted locomotion transitions, `EscapeAir` `setPassableCheck(1, 0)`, Tier 3 ground F0 hold). |
| `0x8070F7F8` | `StageObject::processUpdate` | Fighter-only post-`execStatus` pass (`CliffWait -> Fall / DamageFall` Mode 2, unified Frame-0 `anim = 0.0` hold + `motion + 0x164 |= 8` + `model->clearSetUpMtx()`). |
| `0x8070F818` | `StageObject::processUpdate` | Native pre-kinetic Fastfall (Plugins 2 & 3 only; honors `AttackAir` F1, platdrop C-stick suppression, ledge F0 guard, `DamageFall` exclusion). |
| `0x8070FE68` | `StageObject::processMapCorrection` | **Issue #3** edge-wavedash-back snap (`AIS[0x10] == 1`, `vy < -0.001f`, `stRayCheck` with 0.1-unit inward grace ray, `outNorm.y > 0.5f`, native `testCollision` + `ground.correct` + `situation.update`). |
| `0x8077F194` | `soStatusModuleImpl::checkTransition` | Fast zero-stack allowlist gate (4 instructions when `g_preMoveMode == 0`). |
| `0x8077F23C` | `soStatusModuleImpl::checkTransition` | Defers buffered input-log transitions to `Process_FixPosition` during pre-movement passes. |
| `0x80780248` | `soStatusModuleImpl::processFixPosition` | **Air-Dodge Item Grab Option A** (`P_prev` + `P_0` coverage guarded by `!LA-Bit[4]`, `!stop.isStop()`, and `RA-Basic[0] == 1`; zero `bla 0x012660`, zero Area #7 mutation). |

### Pure-Deletion `Physics.asm` Diffs (`diffs/`)
- [diffs/base_gct_a_Physics.asm.diff](diffs/base_gct_a_Physics.asm.diff) (`-365 / +0` lines): Removes Ledge Release gravity (`$80867AE4`, `$80868034`), Air Dodges (`$80884F68..$80885040`), and Jumps (`$8086BD34..$8086C2E8`). Keeps `Refresh ECB Diamond` (`$80132BA0`, still used by `$80792F24`), Frame-0 fastfall ledge guard (`$80867F5C`, `$80871DF0`), Instant Fastfalls, Momentum Shifts / DJC, Landing Fix, and Teeter.
- [diffs/base_gct_b_Physics.asm.diff](diffs/base_gct_b_Physics.asm.diff) (`-419 / +0` lines): Base GCT A plus removal of Instant Fastfalls (`$8083A328`, `$80867EF0`).

---

## Live Dolphin Verification Summary

All 3 plugins were verified live in Dolphin against Stock Project+ 3.2.1 (deterministic single-core mode):

- **Wavelands & Wavedashes:** Exact Melee `2.79` landing-frame wavelands (`Fox BF`, `Bowser FD SH`, `FD ground wavedashes`, `BF fastfall waveland`, `Smashville moving platform`); `upward_off_-1` escapes cleanly airborne.
- **`EscapeAir` (`0x21`):** Exact `49f` duration, strictly monotonic `anim = [0.0, 1.0, ..., 48.0]`, exact Frame 4-29 intangibility (`26f`).
- **Issue #3 Edge Wavedash Back (`18/18`):** Fox, Marth, and Bowser on FD + Fox on Yoshi's Story slope clamp to `LandingFallSpecial -> Fall` (`dx = 0.000, y = 0.010`) on frame-perfect `45deg` and `shallow` edge wavedashes, while `1f-late` and pure horizontal stay airborne like Melee 1.02.
- **Air-Dodge Item Grab Option A:** Verified `P_prev` catch + same-frame catch-hold (`!LA-Bit[4]`), `P_0` Frame-0 catch (`rel = -17.55` catches on Frame 0 `FixPos`), and Peach Turnip AGT (`dx = 2.79 -> 2.511 -> 0.6228`).
- **Ledgedash & ECB Lock:** True Melee XY Fox ledgedash (`f=6 LFS`, `mot_x = 2.394 / 2.660`); clean 9-frame Jump/DJ ECB bottom lock `[5..13]` with zero `f=13` early-unlock spike.
- **DJC (`5/5`):** Mewtwo, Yoshi, Ness, Peach, and Lucas all match Stock 3.2.1 vertical displacement sequences to 4 decimal places.
- **Fastfall & WallJump (Plugins 2 & 3):** Native pre-kinetic Fastfall (`f=22 -> -3.4`, `AttackAir` F1, platdrop C-stick suppression, ledge F0 guard, `DamageFall` block) and pre-movement WallJump (`f0_dy = 0.0, anim = 0.0`).
- **Grounded Movement (Plugin 3):** Frame-0 `Walk` (`f0_dx = 0.19705`), `RunBrake` (`1.82`), and `TurnRun` (`1.78`) while keeping `Dash` F0 `dx = 0.0`, `f1_dx = 2.02`, 11f Dash, 4f `AttackS4Start` DCFSmash, and `A + Stick` priority intact.
- **Projectiles (`22/22` across 8 fighters):** Fox, Falco, Mario, Samus, Diddy, Link, Peach, and Snake all verified across Plugins 1, 2, and 3 with 0 origin-spawn bugs and 4-decimal relative spawn parity.

---

## Building From Source

Requires Metrowerks CodeWarrior PowerPC (`mwcceppc.exe` / `mwldeppc.exe` 4.2), `elf2rel.exe`, and [BrawlHeaders](https://github.com/Project-Plus-Development-Team/BrawlHeaders) (with `RSBE01.lst`).

```bash
python scripts/build_plugins.py all \
  --mwcc-dir /path/to/MWCC4_2 \
  --elf2rel /path/to/elf2rel.exe \
  --brawl-headers /path/to/BrawlHeaders
```

You can also pass paths via environment variables (`MWCC_DIR`, `ELF2REL`, `BRAWL_HEADERS`) and target a single build (`smoke`, `tier1`, `tier2`, `tier3`, or `all`). Compiled `.rel` modules are written to `out/`.

---

## Credits

- **Project+ Development Team** (Project+ 3.2.1, `Physics.asm`, `Memory.asm`, `BrawlHeaders`)
- **Sammi Husky & Kapedani** (Syringe Core / plugin framework)
- **DukeItOut, Eon, Fudgepop01, Magus** (original Project+ physics, directional air-dodge, and ECB research and code)
