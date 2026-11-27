# Project+ 3.2.1 Physics Plugins (Syringe v0.6.0 C++)

Compartmentalized Syringe v0.6.0 C++ `.rel` physics plugins for **Project+ 3.2.1** (`RSBE01`).

- **Standalone Zero-GCT-Edit Plugins (`v1.1.0`, Recommended):** Drop-in `.rel` files for **unmodified Stock Project+ 3.2.1** (`RSBE01.GCT` and `NETPLAY.GCT` stay 100% untouched). Fix last-frame wavelands, legacy `2.79` waveland distance, and pre-3.2 air-dodge item grabs with **zero ECB changes** and **zero ledgedash regressions**. Independent and composable (install either `.rel` alone or both together).
- **Full-Engine Experimental Tiers (`v1.0.0`, Legacy):** Larger engine rewrites (`PPlusAirborneFix.rel`, `PPlusCleanEngine.rel`, `PPlusMeleeGround.rel`) paired with pure-deletion `Physics.asm` Base GCTs. Kept in this repository for reference.

---

## Standalone Plugins (`v1.1.0` - Zero GCT Edits, Zero ECB Changes)

Both plugins target **unmodified Stock Project+ 3.2.1** (`sy_core.rel` v0.6.0, `sora_melee.rel` module ID `27`), use **100% disjoint hook addresses**, and store all runtime state in plugin `.bss` inside Syringe Heap 60 (zero Brawl memory squatting, zero `.pac`/`.rel`/`GCT` edits).

| Plugin | REL ID | Size | GCT Edits | Composable | Scope |
|---|---:|---:|---|---|---|
| **`PPlusWavelandFix.rel`** | `0x5022` | 2,984 B | **None** | Yes | Removes forced normal `Landing` on the last airborne frame (descending-only `vy <= 0.0` pre-movement `EscapeAir`, leaving all rising ledgedashes untouched) + restores Legacy P+ `2.79` waveland speed/distance on non-instant `EscapeAir` landings (`ea >= 1`) without buffing mid-air air-dodge travel. **Strict zero ECB changes.** |
| **`PPlusItemGrabFix.rel`** | `0x5021` | 2,240 B | **None** | Yes | Restores legacy pre-3.2 "item grab before air-dodge" (`P_prev`) across all directions (rising and descending, forward/upward/backward/downward) while preserving clean Frame-0 post-displacement (`P_0`) pickup with zero same-frame drops and an exact 5-frame Stack 9 catch window. |

### Quick Install (`v1.1.0`)

Download a bundle from the [Releases](../../releases) page (single parent `.zip` with plain folders inside, no nested zips, no Brawl ISO included):

- **Drop-In `.rel` Files Only (~15 KB, Wii / Manual SD):** Copy `Project+/pf/PLUGINS/PPlusWavelandFix.rel`, `PPlusItemGrabFix.rel`, or both into `/Project+/pf/PLUGINS/` on your unmodified Stock Project+ 3.2.1 SD card. **Do not overwrite your GCT.** Remove the `.rel` file(s) at any time to revert cleanly to Stock 3.2.1.
- **Ready-to-Use `sd.raw` (~1.72 GiB, Win / Mac / Linux):** Extract into its own folder, point Dolphin's `Options -> Configuration -> Wii -> SD Card Path` to it, tick **Insert SD Card** and **Allow Writes to SD Card**, and **untick "Automatically Sync with Folder"**.
- **Portable Windows Dolphin (~1.76 GiB, Extract & Play):** Extract into its own folder (`portable.txt` keeps your existing Project+ install untouched), set **Default ISO** to your Super Smash Bros. Brawl (USA, Rev 2) ISO, and launch **Project+ Offline Launcher**.

> **Compatibility note:** Do **not** mix `v1.1.0` standalone plugins (`PPlusWavelandFix.rel` / `PPlusItemGrabFix.rel`) with `v1.0.0` Tier 1-3 plugins (`PPlusAirborneFix.rel` / `PPlusCleanEngine.rel` / `PPlusMeleeGround.rel`), as both hook `0x8070F7D4`, `0x8070F7F8`, `0x8070FE68`, `0x8077F194`, `0x8077F23C`, and `0x80780248`.

### Hook Sites (`v1.1.0`, `sora_melee.rel` module ID `27`)

All 10 hook addresses are unhooked in Stock Project+ 3.2.1 and disjoint between the two plugins:

**`PPlusWavelandFix.rel` (7 hooks, `pplus_physics/standalone/waveland_fix.cpp`):**

| Address | Function | Purpose |
|---|---|---|
| `0x8070F7D4` | `StageObject::processUpdate` | Fighter-only pre-`execStatus` pass: when airborne and descending (`vy <= 0.0`), checks `EscapeAir (0x21)` ahead of movement/landing and enables soft-platform passable check (`setPassableCheck(1, 0)`). Rising air-dodges (`vy > 0.0`) and ground wavedashes stay untouched on Stock 3.2.1. |
| `0x8070F7F8` | `StageObject::processUpdate` | Holds Frame-0 `EscapeAir` `anim = 0.0` (`motion + 0x164 |= 8`, `model->clearSetUpMtx()`) for exact 49-frame duration (`[0.0..48.0]`) and Frame 4-29 intangibility. |
| `0x8070FC98` | `StageObject::processUpdate` | Post-`ground.update()`: preserves `curDiamond = prevDiamond + (dx, dy)` on Frame 0 of pre-moved `EscapeAir` for strict zero ECB change. |
| `0x8070FE68` | `StageObject::processMapCorrection` | Post-`situation.update()`: when landing from `EscapeAir` after `>= 1` airborne frames while directional drift is active (`!RA-Bit[16]`), multiplies `stopEnergy.vx` by `10/9` to undo Stock 3.2.1's extra `0.9x` decay (restoring Legacy `3.10 * 0.9^k` on wavelands and 1f horizontal ledgedashes without buffing mid-air travel). |
| `0x8077F194` | `soStatusModuleImpl::checkTransition` | Allowlists `ST_ESCAPE_AIR (0x21)` only while the descending pre-move pass is active. |
| `0x8077F23C` | `soStatusModuleImpl::checkTransition` | Defers buffered input-log transitions to `Process_FixPosition` during the pre-move pass. |
| `0x80884F3C` | `EscapeAir::initStatus` | On the descending pre-move path, replays Brawl's `RA-Bit[18]/[19]` damage/tumble flag checks and jumps to `0x80885024`, cleanly bypassing Stock 3.2.1's `$80884FD8` FixPosition teleport without editing the GCT. |

**`PPlusItemGrabFix.rel` (3 hooks, `pplus_physics/standalone/item_grab_fix.cpp`):**

| Address | Function | Purpose |
|---|---|---|
| `0x8077FDCC` | `soStatusModuleImpl::changeStatus` | Pre-`initStatus`: when an empty-handed airborne fighter enters `EscapeAir (0x21)`, runs Action Entry + Stack 9 (`mask = 5`, `dt = 0.0`) at `P_prev` before Stock 3.2.1's `$80884FD8` teleport moves the fighter. |
| `0x8077FE2C` | `soStatusModuleImpl::changeStatus` | Post-`initStatus`: skips Brawl's `interpretCmd(0, 5)` if `P_prev` already caught an item (preventing same-frame drops via `0x80FADBB4` and keeping `RA-Basic[0] == 1`) or if `curPos == prevPos` (`PPlusWavelandFix` descending path); otherwise resets `RA-Basic[0] = 0` so Stack 9 also checks `P_0` once on Frame 0. |
| `0x80780248` | `soStatusModuleImpl::processFixPosition` | When composed with `PPlusWavelandFix.rel`, runs Stack 9 once at `P_0` in Frame-0 `FixPosition` if `P_prev` did not catch an item (`!LA-Bit[4]`, `!isHaveItem(0)`, `!stop.isStop()`, `RA-Basic[0] == 1`). |

### Live Dolphin Verification (`v1.1.0`)

Verified live in deterministic single-core Dolphin against unmodified Stock Project+ 3.2.1 across all four configurations (Stock 3.2.1, `PPlusItemGrabFix.rel` alone, `PPlusWavelandFix.rel` alone, and both plugins together):

- **Bowser FD Short-Hop Wavelands:**
  - `down_right` (`off_-3 / -2 / -1`): Stock 3.2.1 gave `2.40856` on `-3/-2` and `FORCED_LANDING` on `-1`. `PPlusWavelandFix.rel` (alone and with `PPlusItemGrabFix.rel`) gives **`WAVELAND`, `mot_x = 2.67618`** on all three (exact match to Legacy 3.1.5).
  - `horiz_right` (`off_-2 / -1`): Stock 3.2.1 gave `2.511` on `-2` and `FORCED_LANDING` on `-1`. Both configs give **`WAVELAND`, `mot_x = 2.79000`** on both (exact match to Legacy 3.1.5).
  - `upward` (`off_-1`): Stock 3.2.1 gave `FORCED_LANDING`. Both configs escape cleanly **`AIRBORNE`**.
- **Fox Battlefield Platform Wavelands:**
  - `horiz_left` (`off_-2 / -1`): Stock 3.2.1 gave `-2.511` on `-2` and `FORCED_LANDING` (`x_end = -28.8391`) on `-1`. Both configs give **`WAVELAND`, `mot_x = -2.79000`, `x_end = -56.0`** (platform edge, exact match to Legacy 3.1.5).
  - `down_left` (`off_-3 / -2 / -1`): Stock 3.2.1 gave `-2.38728` on `-3/-2` and `FORCED_LANDING` on `-1`. Both configs give **`WAVELAND`, `mot_x = -2.65254`, `x_end = -56.0`** on all three (exact match to Legacy 3.1.5).
- **FD Ground Wavedashes (Fox, Bowser, Luigi, Ganondorf):** Bit-exact match to Stock Project+ 3.2.1 (`total_dx` identical to 4 decimals).
- **Rising Ledgedashes (Fox, Diddy Kong, Marth):** Zero wall-stalls, zero float-aways, zero timing/GALINT/ECB changes, and Legacy `2.79` landing speed restored on 1-frame horizontal ledgedashes:
  - Diddy Kong `horiz ad7..ad12`: `ea = 1, vx = 2.790, dx = +31.47` on every frame; `45deg ad10..11`: `ea = 0, vx = 2.304, dx = +24.84`.
  - Marth `horiz ad9..ad12`: `ea = 1, vx = 2.790, dx = +32.91`; `ad13`: `ea = 0, vx = 2.790, dx = +33.90`.
  - Fox `45deg ad4..5`: `ea = 0, vx = 2.304, dx = +22.08`; `horiz ad5`: `ea = 1, vx = 2.790, dx = +27.89`.
- **Air-Dodge Item Grab (`PPlusItemGrabFix.rel`, Peach Turnip Z-Drop on FD):**
  - Rising `L_up` away (`ad = 13, vy = +1.72, ry = +0.30`): Stock 3.2.1 **misses**; `PPlusItemGrabFix.rel` alone and with `PPlusWavelandFix.rel` **catch at `P_prev`**.
  - Rising `L_down` toward (`ad = 15, 16`): **catches at `P_0`** across all configs.
  - Descending `L_right` forward-away (`ad = 48, vy = -1.16, rx = -5.77`): Stock 3.2.1 **misses**; `PPlusItemGrabFix.rel` alone, `PPlusWavelandFix.rel` alone, and both together **catch at `P_prev`**.
  - Descending `L_left` toward (`ad = 50, 52, vy = -1.32 / -1.48`): Stock 3.2.1 and `PPlusItemGrabFix.rel` alone catch on Frame 0 (`Y(F1)`); `PPlusWavelandFix.rel` alone catches 1 frame late (`Y(F2)`); **both together catch on Frame 0 (`Y(F1)`)** via `0x80780248`.
  - Same-frame catch-hold (`!LA-Bit[4]`) and Peach Turnip AGT pass with zero same-frame drops.
- **`EscapeAir` Integrity (Rising & Descending):** Exact `49f` duration, strictly monotonic `anim = [0.0..48.0]`, exact Frame 4-29 intangibility (`26f`), no mid-air air-dodge travel buff.
- **Zero ECB Changes & Full Non-Regression (Both Plugins Together):**
  - Fox ground-jump ECB bottom lock: exact **10 frames** (`[5..14]`, `f=13 JumpAerial ecb_by = 14.556`, `f=14 ecb_by = 18.512`, unlocks on `f=15`), identical to Stock 3.2.1.
  - Knuckles Battlefield fullhop apex: `apex_f = 29, apex_y = 34.27998, apex_ecb_by = 37.86822` (`0.00000` delta vs Stock 3.2.1).
  - Lucas DJC: `aa_dy_seq = [0.498, 0.124, -0.001, -0.126, -0.251, -0.376]` (`0.0000` delta vs Stock 3.2.1).
  - **Projectiles (`22/22` across 8 fighters):** Fox, Falco, Mario, Samus, Diddy Kong, Link, Peach, and Snake all match Stock Project+ 3.2.1 to **4 decimal places (`0` diffs)** with `0` new origin-spawn bugs.

---

## Full-Engine Experimental Tiers (`v1.0.0` - Requires Paired Base GCT)

These three earlier tiers compile from `pplus_physics/source/` via `-DPHYSICS_TIER=1|2|3` and pair with pure-deletion `Physics.asm` Base GCTs (`diffs/`). They move broader locomotion sets (`Jump`, `JumpAerial`, `Fly`, `EscapeAir`, `CliffWait`, and optionally `Fastfall`, `WallJump`, and grounded states) into `Process_Update`.

> **Known `v1.0.0` tradeoffs (why `v1.1.0` standalone plugins exist):** Moving rising `EscapeAir` pre-movement in Tiers 1-3 changes ledgedash collision timing and causes wall-stalls / shortened horizontal slides on certain rising ledgedashes (such as Diddy Kong horizontal ledgedashes). Moving `Jump (0x0B)` pre-movement also shifts Stock P+'s ground-jump `AIS[0x10]` ECB bottom lock from 10 frames `[5..14]` to 9 frames `[5..13]`.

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
# Build only the v1.1.0 standalone zero-GCT-edit plugins:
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
