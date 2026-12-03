# Experimental Full-Engine Tiers (`v1.0.0`, Legacy)

These three earlier plugins compile from `pplus_physics/source/` via `-DPHYSICS_TIER=1|2|3` and pair with pure-deletion `Physics.asm` Base GCTs (`diffs/`). They move broader locomotion sets (`Jump`, `JumpAerial`, `Fly`, `EscapeAir`, `CliffWait`, and optionally `Fastfall`, `WallJump`, and grounded states) into `Process_Update`.

They are kept in this repository for reference. For gameplay on Stock Project+ 3.2.1, use the `v1.2.2` standalone zero-GCT-edit plugins described in the [README](../README.md).

## Why the Standalone Plugins Replaced Tiers 1-3

- Moving rising `EscapeAir` pre-movement in Tiers 1-3 alters ledgedash collision timing and causes wall-stalls or shortened horizontal slides on certain rising ledgedashes (such as Diddy Kong horizontal ledgedashes).
- Moving `Jump (0x0B)` pre-movement shifts Stock Project+'s ground-jump `AIS[0x10]` ECB bottom lock from 10 frames `[5..14]` to 9 frames `[5..13]`.
- Tiers 1-3 require custom Base GCTs (`Base GCT A` or `Base GCT B`) instead of unmodified Stock 3.2.1 `RSBE01.GCT` / `NETPLAY.GCT`.

> **Compatibility:** Do **not** combine `v1.0.0` Tier 1-3 plugins with the standalone plugins (`PPlusWavelandFix.rel` / `PPlusItemGrabFix.rel`). They overlap on six hook addresses: `0x8070F7D4`, `0x8070F7F8`, `0x8070FE68`, `0x8077F194`, `0x8077F23C`, and `0x80780248`.

## Plugin Matrix

| Plugin | REL ID | Size | Paired Base GCT | Scope |
|---|---:|---:|---|---|
| **`PPlusAirborneFix.rel`** (Tier 1) | `0x5011` | 4,064 B | **Base GCT A** (`-365 / +0` lines) | Pre-movement `Jump (0x0B)`, `JumpAerial (0x0C)`, `Fly (0x0D)`, `EscapeAir (0x21)`, and `CliffWait -> Fall / DamageFall`; unified Frame-0 `anim = 0.0` hold; Issue #3 edge-wavedash-back snap (`0x8070FE68`); Air-Dodge Item Grab Option A (`0x80780248`). Fastfall, WallJump, and grounded movement untouched. |
| **`PPlusCleanEngine.rel`** (Tier 2) | `0x5012` | 5,040 B | **Base GCT B** (`-419 / +0` lines) | Everything in Tier 1, plus native pre-kinetic **Fastfall** (`0x8070F818`) and pre-movement **WallJump (`0x67`)**. Grounded movement untouched. |
| **`PPlusMeleeGround.rel`** (Tier 3) | `0x5013` | 5,168 B | **Base GCT B** (`-419 / +0` lines) | Everything in Tier 2, plus pre-movement grounded `Walk (0x01)`, `Run (0x04)`, `RunBrake (0x05)`, `TurnRun (0x08)`, and `Squat (0x11)`, while keeping `Dash (0x03)`, `Turn (0x06)`, and `TurnDash (0x07)` in `FixPosition`. |

## Verification Notes (`v1.0.0`, Dolphin)

- **Pure-deletion `Physics.asm` diffs:** [base_gct_a_Physics.asm.diff](../diffs/base_gct_a_Physics.asm.diff) (`-365 / +0` lines) and [base_gct_b_Physics.asm.diff](../diffs/base_gct_b_Physics.asm.diff) (`-419 / +0` lines).
- **Issue #3 Edge Wavedash Back (`18/18`):** All 8 frame-perfect downward (`45deg` and shallow) edge wavedashes on FD (Fox, Marth, Bowser) and Yoshi's Story (Fox) clamp to `LandingFallSpecial -> Fall`; all 6 `1f-late` and all 4 horizontal cases stay airborne.
- **Ground-Jump ECB Bottom Lock:** Pre-movement `Jump (0x0B)` shifts Stock Project+'s ground-jump `AIS[0x10]` bottom lock from 10 frames `[5..14]` to 9 frames `[5..13]` (unlocking on `f=14` at `ecb_rel = 4.85165` with zero `f=13` early-unlock spike). Double jump (`JumpAerial`) does not reset the ECB lock.
- **Fox Ledgedash & DJC:** Fox `f=6 LFS` (`mot_x = 2.40856`); 5/5 DJC fighters (Mewtwo, Yoshi, Ness, Peach, Lucas) match Stock 3.2.1 vertical displacement sequences.
- **Fastfall & WallJump (Tiers 2-3):** Fastfall (`f=22 -> -3.4`, `AttackAir` F1 `-3.4`, `DamageFall` blocked) and WallJump (`f0_dy = 0.0, f0_anim = 0.0`).
- **Grounded Locomotion (Tier 3):** `Walk` (`f0_dx = 0.19705`), `RunBrake` (`f0_dx = 1.82`), and `TurnRun` (`f0_dx = 1.78`), with `Dash` kept at `f0_dx = 0.0`, `f1_dx = 2.02`, `11f` Dash, and `AttackS4Start` priority intact.
- **Projectiles (`22/22` across 8 fighters):** `0` new origin-spawn bugs across Tiers 1-3 (`10` bone-constrained attached-article spawn frames, identical to Stock 3.2.1); fighter-relative 4-decimal spawn parity on `21/22` articles in Tiers 1-2 and `10/22` in Tier 3 (where Frame-0 `Walk` shifts grounded spawn coordinates).
