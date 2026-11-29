# Project+ 3.2.1 Physics Plugins (Syringe v0.6.0 C++)

Compartmentalized Syringe v0.6.0 C++ `.rel` physics plugins for **Project+ 3.2.1** (`RSBE01`).

- **Standalone Zero-GCT-Edit Plugins (`v1.2.0`, Recommended):** Drop-in `.rel` files for **unmodified Stock Project+ 3.2.1** (`RSBE01.GCT` and `NETPLAY.GCT` stay 100% untouched). Fix last-frame wavelands, legacy `2.79` waveland distance, **same-frame landing double jumps / multi-jumps**, and pre-3.2 air-dodge item grabs with **zero ECB changes** and **zero ledgedash regressions**. Independent and composable (install either `.rel` alone or both together).
- **Full-Engine Experimental Tiers (`v1.0.0`, Legacy):** Larger engine rewrites (`PPlusAirborneFix.rel`, `PPlusCleanEngine.rel`, `PPlusMeleeGround.rel`) paired with pure-deletion `Physics.asm` Base GCTs. Kept in this repository for reference.

---

## Standalone Plugins (`v1.2.0` - Zero GCT Edits, Zero ECB Changes)

Both plugins target **unmodified Stock Project+ 3.2.1** (`sy_core.rel` v0.6.0, `sora_melee.rel` module ID `27`), use **100% disjoint hook addresses**, and store all runtime state in plugin `.bss` inside Syringe Heap 60 (zero Brawl memory squatting, zero `.pac`/`.rel`/`GCT` edits).

| Plugin | REL ID | Size | GCT Edits | Composable | Scope |
|---|---:|---:|---|---|---|
| **`PPlusWavelandFix.rel`** | `0x5022` | 3,744 B | **None** | Yes | (1) Removes forced normal `Landing` on the last airborne frame for wavelands (descending-only `vy <= 0.0` pre-movement `EscapeAir`, leaving all rising ledgedashes untouched); (2) removes forced normal `Landing` on the exact landing frame for double-jumps and multi-jumps (`JumpAerial 0x0C` / `Fly 0x0D` in `Process_MapCorrection` before `situation.update()`, leaving all mid-air jumps and ledgedashes untouched); (3) restores Legacy P+ `2.79` waveland speed/distance on non-instant `EscapeAir` landings (`ea >= 1`) without buffing mid-air air-dodge travel. **Strict zero ECB changes.** |
| **`PPlusItemGrabFix.rel`** | `0x5021` | 2,240 B | **None** | Yes | Restores legacy pre-3.2 "item grab before air-dodge" (`P_prev`) across all directions (rising and descending, forward/upward/backward/downward) while preserving clean Frame-0 post-displacement (`P_0`) pickup with zero same-frame drops and an exact 5-frame Stack 9 catch window. |

> **Peach Float & Mewtwo Hover on `Down + Jump` (Legacy P+ Behavior Preserved):** To keep `v1.2.0` strictly universal with zero character-specific status IDs (`>= 0x112`) and preserve legacy Project+ float/hover behavior, the landing-frame jump hook allowlists only common `JumpAerial (0x0C)` and `Fly (0x0D)`. Regular Jump, Tap-Jump, and DJC aerials on the exact landing frame work cleanly for both Peach and Mewtwo (and instant ground-level Float/Hover out of JumpSquat is unaffected). Pressing **`Down + Jump` while falling on the exact landing frame** (`off = -1`) as Peach (`0x11E` Float) or Mewtwo (`0x120` Hover) intentionally lands in normal `0x16` Landing, matching both **Legacy Project+ 3.1.5** and **Stock Project+ 3.2.1** (verified live against verbatim 3.1.5 `Physics.asm`). All other 40 fighters (including Ness, Lucas, Yoshi, all 6 multi-jumpers, glide fighters, and Ganondorf) pass both regular Jump and `Down + Jump` cleanly on the landing frame.

### Quick Install (`v1.2.0`)

Download a bundle from the [Releases](../../releases) page (single parent `.zip` with plain folders inside, no nested zips, no Brawl ISO included):

- **Drop-In `.rel` Files Only (~15 KB, Wii / Manual SD):** Copy `Project+/pf/PLUGINS/PPlusWavelandFix.rel`, `PPlusItemGrabFix.rel`, or both into `/Project+/pf/PLUGINS/` on your unmodified Stock Project+ 3.2.1 SD card. **Do not overwrite your GCT.** Remove the `.rel` file(s) at any time to revert cleanly to Stock 3.2.1.
- **Ready-to-Use `sd.raw` (~1.72 GiB, Win / Mac / Linux):** Extract into its own folder, point Dolphin's `Options -> Configuration -> Wii -> SD Card Path` to it, tick **Insert SD Card** and **Allow Writes to SD Card**, and **untick "Automatically Sync with Folder"**.
- **Portable Windows Dolphin (~1.76 GiB, Extract & Play):** Extract into its own folder (`portable.txt` keeps your existing Project+ install untouched), set **Default ISO** to your Super Smash Bros. Brawl (USA, Rev 2) ISO, and launch **Project+ Offline Launcher**.

> **Compatibility note:** Do **not** mix standalone plugins (`PPlusWavelandFix.rel` / `PPlusItemGrabFix.rel`) with `v1.0.0` Tier 1-3 plugins (`PPlusAirborneFix.rel` / `PPlusCleanEngine.rel` / `PPlusMeleeGround.rel`), as both hook `0x8070F7D4`, `0x8070F7F8`, `0x8070FE68`, `0x8077F194`, `0x8077F23C`, and `0x80780248`.

### Hook Sites (`v1.2.0`, `sora_melee.rel` module ID `27`)

All 11 hook addresses are unhooked in Stock Project+ 3.2.1 and disjoint between the two plugins:

**`PPlusWavelandFix.rel` (8 hooks, `pplus_physics/standalone/waveland_fix.cpp`):**

| Address | Function | Purpose |
|---|---|---|
| `0x8070F7D4` | `StageObject::processUpdate` | Fighter-only pre-`execStatus` pass: when airborne and descending (`vy <= 0.0`), checks `EscapeAir (0x21)` ahead of movement/landing and enables soft-platform passable check (`setPassableCheck(1, 0)`). Rising air-dodges (`vy > 0.0`) and ground wavedashes stay untouched on Stock 3.2.1. |
| `0x8070F7F8` | `StageObject::processUpdate` | Holds Frame-0 `EscapeAir` `anim = 0.0` (`motion + 0x164 |= 8`, `model->clearSetUpMtx()`) for exact 49-frame duration (`[0.0..48.0]`) and Frame 4-29 intangibility. |
| `0x8070FC98` | `StageObject::processUpdate` | Post-`ground.update()`: preserves `curDiamond = prevDiamond + (dx, dy)` on Frame 0 of pre-moved `EscapeAir` for strict zero ECB change. |
| `0x8070FE50` | `StageObject::processMapCorrection` | Pre-`situation.update()`: fires **only** when an airborne fighter just touched floor (`isTouch(8) && !isAttachCliff && !isStop && status != EscapeAir`). Runs Brawl's own `statusCheckTransition` allowlisted strictly to `JumpAerial (0x0C)` and `Fly (0x0D)` before `situation.update()` resets jump counts. Reuses Stock 3.2.1's `$8086BE60` / `$8086C28C`+`$8086C2E8` jump hooks directly, and for motion-driven DJC fighters restores `prevY` + clears floor contact via `$80132BA0(acc, 0)` + restores `curDiamond = prevDiamond + (dx, 0)` (zero Frame-0 ECB lift). |
| `0x8070FE68` | `StageObject::processMapCorrection` | Post-`situation.update()`: when landing from `EscapeAir` after `>= 1` airborne frames while directional drift is active (`!RA-Bit[16]`), multiplies `stopEnergy.vx` by `10/9` to undo Stock 3.2.1's extra `0.9x` decay (restoring Legacy `3.10 * 0.9^k` on wavelands and 1f horizontal ledgedashes without buffing mid-air travel). |
| `0x8077F194` | `soStatusModuleImpl::checkTransition` | Allowlists `ST_ESCAPE_AIR (0x21)` in mode 1 (`0x8070F7D4`), or `ST_JUMP_AERIAL (0x0C)` / `ST_FLY (0x0D)` in mode 2 (`0x8070FE50`). |
| `0x8077F23C` | `soStatusModuleImpl::checkTransition` | Defers buffered input-log transitions to `Process_FixPosition` during pre-move / landing-rescue passes. |
| `0x80884F3C` | `EscapeAir::initStatus` | On the descending pre-move path (mode 1 only), replays Brawl's `RA-Bit[18]/[19]` damage/tumble flag checks and jumps to `0x80885024`, cleanly bypassing Stock 3.2.1's `$80884FD8` FixPosition teleport without editing the GCT. |

**`PPlusItemGrabFix.rel` (3 hooks, `pplus_physics/standalone/item_grab_fix.cpp`):**

| Address | Function | Purpose |
|---|---|---|
| `0x8077FDCC` | `soStatusModuleImpl::changeStatus` | Pre-`initStatus`: when an empty-handed airborne fighter enters `EscapeAir (0x21)`, runs Action Entry + Stack 9 (`mask = 5`, `dt = 0.0`) at `P_prev` before Stock 3.2.1's `$80884FD8` teleport moves the fighter. |
| `0x8077FE2C` | `soStatusModuleImpl::changeStatus` | Post-`initStatus`: skips Brawl's `interpretCmd(0, 5)` if `P_prev` already caught an item (preventing same-frame drops via `0x80FADBB4` and keeping `RA-Basic[0] == 1`) or if `curPos == prevPos` (`PPlusWavelandFix` descending path); otherwise resets `RA-Basic[0] = 0` so Stack 9 also checks `P_0` once on Frame 0. |
| `0x80780248` | `soStatusModuleImpl::processFixPosition` | When composed with `PPlusWavelandFix.rel`, runs Stack 9 once at `P_0` in Frame-0 `FixPosition` if `P_prev` did not catch an item (`!LA-Bit[4]`, `!isHaveItem(0)`, `!stop.isStop()`, `RA-Basic[0] == 1`). |

### Live Dolphin Verification (`v1.2.0`)

Verified live in deterministic single-core Dolphin against unmodified Stock Project+ 3.2.1 (both plugins composed together and standalone):

- **Same-Frame Landing Double-Jump / Multi-Jump (`off = -1`, 26 fighters tested across every jump archetype):**
  - **Standard single-DJ (`0x0C`):** Fox, Falco, Marth, Bowser, Captain Falcon, Diddy Kong, Ganondorf, Luigi, Squirtle, Ice Climbers (Popo + Nana), Olimar (w/ 3 active Pikmin), Knuckles, R.O.B., Snake - all escape cleanly into `0x0C` (`sit = 2`) on `off = -1` (neutral, directional drift, tap-jump, fastfall, platforms, Yoshi's Story slopes, Smashville moving platform, BF slide-off) where Stock 3.2.1 forced `0x16` Landing.
  - **All 6 multi-jumpers (`0x0D`):** Kirby, Jigglypuff, King Dedede, Meta Knight, Pit, Charizard - all escape cleanly into `0x0D` (`sit = 2`) on Jump, `Down + Jump`, and held Jump into glide.
  - **All 5 motion-driven DJC fighters (`0x0C`):** Peach, Yoshi, Mewtwo, Ness, Lucas - all enter `0x0C` (`sit = 2`, `anim = 0.0`) with exact Frame-0/Frame-1 ECB parity vs Stock 3.2.1 `off = -2` (and pass tap-jump + DJC aerials off `off = -1`; Ness/Lucas/Yoshi also pass `Down + Jump`).
  - **Zero blast radius & guardrails:** `0` diffs across all 15 benchmark characters on `off = -2` (mid-air descending DJ) and `off = +0` (already grounded `0x16`); zero-jumps-left guardrails pass on Fox, Kirby (all 5 `Fly` jumps spent), and Peach; active N-air lockout lands in `0x18`; genuine `FallSpecial (0x10)` via Up-B lands in `0x19` (bit-exact); active `DamageFly (0x45)` hitstun blocks `X`/`L` (bit-exact) and `L` teching (`0x60` Passive) remains intact through `off = -1`; Kirby `CliffCatch (0x75)` with 4 jumps left is bit-exact to Stock 3.2.1.
- **Bowser FD Short-Hop & Fox Battlefield Platform Wavelands:**
  - Bowser FD SH `down_right` (`off_-3 / -2 / -1`): **`WAVELAND`, `mot_x = 2.67618`**; `horiz_right` (`off_-2 / -1`): **`WAVELAND`, `mot_x = 2.79000`**; `upward` (`off_-1`): **`AIRBORNE`** (exact match to Legacy 3.1.5).
  - Fox BF Plat `horiz_left` (`off_-2 / -1`): **`WAVELAND`, `mot_x = -2.79000`, `x_end = -56.0`**; `down_left` (`off_-3 / -2 / -1`): **`WAVELAND`, `mot_x = -2.65254`, `x_end = -56.0`**.
  - Real Yoshi's Story slopes (Fox, Yoshi, Peach, Lucas), Smashville moving platform (Fox), Ice Climbers, Charizard, Luigi, Squirtle, and Olimar all waveland cleanly on `off = -1`.
- **FD Ground Wavedashes, Rising Air Dodges, Late Air Dodges & Rising Ledgedashes:**
  - FD ground wavedashes (`ea = 0`), rising `EscapeAir (vy > 0)`, and late air-dodge landings (`RA-Bit[16] == 1`) are **bit-exact** to Stock 3.2.1 (zero double-boost).
  - Rising ledgedashes (Fox, Diddy Kong, Marth): zero wall-stalls, zero timing/GALINT/ECB shifts, Legacy `2.79` speed restored on 1f horizontal ledgedashes (`Diddy horiz ad7..12: vx = 2.790, dx = +31.47`; `Marth horiz ad9..12: vx = 2.790, dx = +32.91`; `Fox 45deg ad4..5: ea = 0, vx = 2.304, dx = +22.08`).
- **Air-Dodge Item Grab (`PPlusItemGrabFix.rel`, Standalone & Composed with `PPlusWavelandFix.rel`):**
  - Peach Turnip Z-drop rising `L_up` (`ad = 13`) and descending forward-away `L_right` (`ad = 48`) catch at `P_prev` (Stock 3.2.1 misses both); descending toward `L_left` (`ad = 50, 52`) catches on Frame 0 (`P_0`) when both plugins are composed; Diddy Banana center-stage simultaneous `off = -1` waveland + grab passes; zero same-frame drops.
- **Zero ECB Changes & Full Non-Regression (Both Plugins Together):**
  - Fox ground-jump ECB bottom lock: exact **10 frames** (`[5..14]`), identical to Stock 3.2.1.
  - Knuckles BF apex (`37.86822`) and Lucas DJC (`0.0000` delta): bit-exact to Stock 3.2.1.
  - **Projectiles (`22/22` across 8 fighters):** Fox, Falco, Mario, Samus, Diddy Kong, Link, Peach, and Snake all match Stock Project+ 3.2.1 to **4 decimal places (`0` diffs)** with `0` new origin-spawn bugs.

---

## Full-Engine Experimental Tiers (`v1.0.0` - Requires Paired Base GCT)

These three earlier tiers compile from `pplus_physics/source/` via `-DPHYSICS_TIER=1|2|3` and pair with pure-deletion `Physics.asm` Base GCTs (`diffs/`). They move broader locomotion sets (`Jump`, `JumpAerial`, `Fly`, `EscapeAir`, `CliffWait`, and optionally `Fastfall`, `WallJump`, and grounded states) into `Process_Update`.

> **Known `v1.0.0` tradeoffs (why the standalone plugins exist):** Moving rising `EscapeAir` pre-movement in Tiers 1-3 changes ledgedash collision timing and causes wall-stalls / shortened horizontal slides on certain rising ledgedashes (such as Diddy Kong horizontal ledgedashes). Moving `Jump (0x0B)` pre-movement also shifts Stock P+'s ground-jump `AIS[0x10]` ECB bottom lock from 10 frames `[5..14]` to 9 frames `[5..13]`.

| Plugin | REL ID | Size | Paired Base GCT | Scope |
|---|---:|---:|---|---|
| **`PPlusAirborneFix.rel`** (Plugin 1) | `0x5011` | 4,064 B | **Base GCT A** (`-365 / +0` lines) | Pre-movement `Jump (0x0B)`, `JumpAerial (0x0C)`, `Fly (0x0D)`, `EscapeAir (0x21)`, and `CliffWait -> Fall / DamageFall`; unified Frame-0 `anim = 0.0` hold; Issue #3 edge-wavedash-back snap (`0x8070FE68`); Air-Dodge Item Grab Option A (`0x80780248`). Fastfall, WallJump, and grounded movement untouched. |
| **`PPlusCleanEngine.rel`** (Plugin 2) | `0x5012` | 5,040 B | **Base GCT B** (`-419 / +0` lines) | Everything in Plugin 1, plus native pre-kinetic **Fastfall** (`0x8070F818`) and pre-movement **WallJump (`0x67`)**. Grounded movement untouched. |
| **`PPlusMeleeGround.rel`** (Plugin 3) | `0x5013` | 5,168 B | **Base GCT B** (`-419 / +0` lines) | Everything in Plugin 2, plus pre-movement grounded `{Walk 0x01, Run 0x04, RunBrake 0x05, TurnRun 0x08, Squat 0x11}` while keeping `Dash (0x03)`, `Turn (0x06)`, and `TurnDash (0x07)` in `FixPosition`. |

### Direct Verification Notes (`v1.0.0`)
- **Pure-deletion `Physics.asm` diffs (`diffs/`):** [base_gct_a_Physics.asm.diff](diffs/base_gct_a_Physics.asm.diff) (`-365 / +0` lines) and [base_gct_b_Physics.asm.diff](diffs/base_gct_b_Physics.asm.diff) (`-419 / +0` lines).
- **Issue #3 Edge Wavedash Back (`18/18`):** All 8 frame-perfect downward (`45deg` and `shallow`) edge wavedashes on FD (Fox, Marth, Bowser) and Yoshi's Story (Fox) clamp to `LandingFallSpecial -> Fall`; all 6 `1f-late` and all 4 horizontal cases stay airborne.
- **Ground-Jump ECB Bottom Lock:** Pre-movement `Jump (0x0B)` shifts Stock P+'s ground-jump `AIS[0x10]` bottom lock from 10 frames `[5..14]` to **9 frames `[5..13]`** (unlocking on `f=14` at `ecb_rel = 4.85165` with zero `f=13` early-unlock spike). Double jump (`JumpAerial`) does **not** reset the ECB lock (same as Stock Project+ 3.2.1).
- **Fox Ledgedash / DJC / Fastfall / WallJump / Grounded:** Fox `f=6 LFS` (`mot_x = 2.40856`); 5/5 DJC fighters (Mewtwo, Yoshi, Ness, Peach, Lucas) match Stock 3.2.1 vertical displacement sequences; Plugins 2-3 Fastfall (`f=22 -> -3.4`, `AttackAir` F1 `-3.4`, `DamageFall` blocked) and WallJump (`f0_dy = 0.0, f0_anim = 0.0`); Plugin 3 grounded `Walk` (`f0_dx = 0.19705`), `RunBrake` (`f0_dx = 1.82`), and `TurnRun` (`f0_dx = 1.78`) with `Dash` kept at `f0_dx = 0.0`, `f1_dx = 2.02`, `11f` Dash, and `AttackS4Start` priority intact.
- **Projectiles (`22/22` across 8 fighters):** `0` new origin-spawn bugs across Plugins 1-3 (`10` bone-constrained attached-article spawn frames, identical to Stock 3.2.1); 4-decimal spawn parity on `21/22` articles in Plugins 1-2 and `10/22` in Plugin 3 (where Frame-0 `Walk` shifts grounded spawn coordinates).

---

## Building From Source

Requires Metrowerks CodeWarrior PowerPC (`mwcceppc.exe` / `mwldeppc.exe` 4.2), `elf2rel.exe`, and [BrawlHeaders](https://github.com/Project-Plus-Development-Team/BrawlHeaders) (with `RSBE01.lst`).

```bash
# Build only the standalone zero-GCT-edit plugins:
python scripts/build_plugins.py standalone \
  --mwcc-dir /path/to/MWCC4_2 \
  --elf2rel /path/to/elf2rel.exe \
  --brawl-headers /path/to/BrawlHeaders

# Or build everything (standalone + Tiers 1-3):
python scripts/build_plugins.py all \
  --mwcc-dir /path/to/MWCC4_2 \
  --elf2rel /path/to/elf2rel.exe \
  --brawl-headers /path/to/BrawlHeaders
```

Paths can also be supplied via environment variables (`MWCC_DIR`, `ELF2REL`, `BRAWL_HEADERS`). Individual targets: `waveland`, `itemgrab`, `standalone`, `tier1`, `tier2`, `tier3`, `smoke`, `all`. Compiled `.rel` modules are written to `out/`.

---

## Credits

- **Project+ Development Team** (Project+ 3.2.1, `Physics.asm`, `Memory.asm`, `BrawlHeaders`)
- **Sammi Husky & Kapedani** (Syringe Core / plugin framework)
- **DukeItOut, Eon, Fudgepop01, Magus** (original Project+ physics, directional air-dodge, and ECB research and code)
