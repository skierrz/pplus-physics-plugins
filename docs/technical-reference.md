# Technical Reference & Verification (`v1.2.1`)

Detailed hook map, binary metadata, and Dolphin verification results for the `v1.2.1` standalone zero-GCT-edit plugins targeting unmodified **Stock Project+ 3.2.1** (`sy_core.rel` v0.6.0, `sora_melee.rel` module ID `27`).

All runtime state lives in plugin `.bss` inside Syringe Heap 60 with zero Brawl memory squatting (no plugin globals stored in unused Brawl RAM or fighter structs) and zero `.pac`, `.rel`, or GCT edits.

## Binary Summary

| Plugin | Source | REL ID | Plugin Meta | Size | SHA-256 |
|---|---|---:|---|---:|---|
| `PPlusWavelandFix.rel` | `pplus_physics/standalone/waveland_fix.cpp` | `0x5022` | `1.2.0` (Syringe `0.6.0`) | 3,744 B | `4617ece1bca6decfa15ff6ef8947d62768be9765c3294bb3dde40c3fdbdd8678` |
| `PPlusItemGrabFix.rel` | `pplus_physics/standalone/item_grab_fix.cpp` | `0x5021` | `1.1.0` (Syringe `0.6.0`) | 1,656 B | `a4885f18874827fb3d956b1da8b5ab49cc705f9fa057c4c8965d7d391436d5e1` |

## Hook Sites (`sora_melee.rel`, Module ID `27`)

All 10 hook addresses are unhooked in Stock Project+ 3.2.1 and disjoint between the two plugins.

### `PPlusWavelandFix.rel` (8 hooks)

| Address | Function | Purpose |
|---|---|---|
| `0x8070F7D4` | `StageObject::processUpdate` | Fighter-only pre-`execStatus` pass: when airborne and descending (`vy <= 0.0`), checks `EscapeAir (0x21)` ahead of movement/landing and enables soft-platform passable check (`setPassableCheck(1, 0)`). Rising air-dodges (`vy > 0.0`) and ground wavedashes stay untouched on Stock 3.2.1. |
| `0x8070F7F8` | `StageObject::processUpdate` | Holds Frame-0 `EscapeAir` `anim = 0.0` (`motion + 0x164 |= 8`, `model->clearSetUpMtx()`) for exact 49-frame duration (`[0.0..48.0]`) and Frame 4-29 intangibility. |
| `0x8070FC98` | `StageObject::processUpdate` | Post-`ground.update()`: preserves `curDiamond = prevDiamond + (dx, dy)` on Frame 0 of pre-moved `EscapeAir` for strict zero ECB change. |
| `0x8070FE50` | `StageObject::processMapCorrection` | Pre-`situation.update()`: fires only when an airborne fighter just touched floor (`isTouch(8, 0) && !isAttachCliff && !isStop && status != EscapeAir`). Runs Brawl's `statusCheckTransition` allowlisted strictly to `JumpAerial (0x0C)` and `Fly (0x0D)` before jump counts reset, reusing Stock 3.2.1's `$8086BE60` and `$8086C28C`+`$8086C2E8` hooks. For motion-driven DJC fighters, restores `prevY`, clears floor contact via `$80132BA0(acc, 0)`, and restores `curDiamond = prevDiamond + (dx, 0)` (zero Frame-0 ECB lift). |
| `0x8070FE68` | `StageObject::processMapCorrection` | Post-`situation.update()`: when landing from `EscapeAir` after `>= 1` airborne frames while directional drift is still active (`!RA-Bit[16]`), multiplies `stopEnergy.vx` by `10/9` to undo Stock 3.2.1's extra `0.9x` decay (restoring Legacy `3.10 * 0.9^k` on wavelands and 1f horizontal ledgedashes without buffing mid-air travel). |
| `0x8077F194` | `soStatusModuleImpl::checkTransition` | Allowlists `ST_ESCAPE_AIR (0x21)` in mode 1 (`0x8070F7D4`), or `ST_JUMP_AERIAL (0x0C)` / `ST_FLY (0x0D)` in mode 2 (`0x8070FE50`). |
| `0x8077F23C` | `soStatusModuleImpl::checkTransition` | Defers buffered input-log transitions to `Process_FixPosition` during pre-move and landing-rescue passes. |
| `0x80884F3C` | `EscapeAir::initStatus` | On the descending pre-move path (mode 1 only), replays Brawl's `RA-Bit[18]/[19]` damage/tumble flag checks and jumps to `0x80885024`, bypassing Stock 3.2.1's `$80884FD8` FixPosition teleport without editing the GCT. |

### `PPlusItemGrabFix.rel` (2 hooks)

| Address | Function | Purpose |
|---|---|---|
| `0x8077FDCC` | `soStatusModuleImpl::changeStatus` | Pre-`initStatus`: when an empty-handed airborne fighter enters `EscapeAir (0x21)` with `!LA-Bit[4]` and `RA-Basic[0] == 0`, calls `soItemManageModule::pickupItem(0, 0xFFFFFFFF, 1, 0)` directly at `P_prev` before Stock 3.2.1's `$80884FD8` displacement. If an item is caught (`isHaveItem(0) != 0`), latches `LA-Bit[4]` (`0x12000004`) and calls `soControllerModule::resetTrigger()` (exact mirror of Stack 9 `0x80FADA44`). Never calls `animCmdInterpret` early, so `ActionMain`, subactions, ECBs, and ledgedash raycasts are untouched. |
| `0x80780248` | `soStatusModuleImpl::processFixPosition` | Frame-0 post-`Process_Update` (`m_isChanged != 0`): when an empty-handed airborne fighter is in `EscapeAir (0x21)` with `!LA-Bit[4]` and `RA-Basic[0] == 1` (composed with `PPlusWavelandFix.rel` descending pre-move), calls `pickupItem(0, 0xFFFFFFFF, 1, 0)` directly at `P_0` and latches `LA-Bit[4]` + `resetTrigger()` on catch. Never modifies `m_isChanged` or triggers extra `interpretCmd` ticks. |

## Live Dolphin Verification (`v1.2.1`)

Verified in deterministic single-core Dolphin against unmodified Stock Project+ 3.2.1 (both plugins composed together and standalone):

### Same-Frame Landing Double-Jump / Multi-Jump (`off = -1`, 25 fighters tested)
- **Standard single-DJ (`0x0C`):** Fox, Falco, Marth, Bowser, Captain Falcon, Diddy Kong, Ganondorf, Luigi, Squirtle, Ice Climbers (with Nana active), Olimar (with 3 active Pikmin), Knuckles, R.O.B., and Snake all escape cleanly into `0x0C` (`sit = 2`) on `off = -1` (neutral, directional drift, tap-jump, fastfall, Battlefield platforms, Yoshi's Story slopes, Smashville moving platform, and BF slide-off) where Stock 3.2.1 forced `0x16` Landing.
- **All 6 multi-jumpers (`0x0D`):** Kirby, Jigglypuff, King Dedede, Meta Knight, Pit, and Charizard all escape cleanly into `0x0D` (`sit = 2`) on Jump, `Down + Jump`, and held Jump into glide.
- **All 5 motion-driven DJC fighters (`0x0C`):** Peach, Yoshi, Mewtwo, Ness, and Lucas enter `0x0C` (`sit = 2`, `anim = 0.0`) with Frame-0/Frame-1 ECB parity matching Stock 3.2.1 `off = -2`, and pass tap-jump and DJC aerials off `off = -1` (Ness, Lucas, and Yoshi also pass `Down + Jump`).
- **Peach Float (`0x11E`) & Mewtwo Hover (`0x120`) on `Down + Jump`:** Verified live against verbatim Project+ 3.1.5 `Source/Project+/Physics.asm`. On `off = -1`, `Down + Jump` lands in `0x16` Landing across true 3.1.5, Stock 3.2.1, and `v1.2.1` (exact same short-hop landing frames: Peach 49, Mewtwo 43; full-hop `off = -1` also lands in `0x16` in all three).
- **Guardrails & non-regression:**
  - `0` diffs across all 15 benchmark fighters on `off = -2` (mid-air descending DJ) and `off = +0` (already grounded `0x16`).
  - Zero-jumps-left guardrails land in `0x16` on Fox, Kirby (all 5 `Fly` jumps spent), and Peach.
  - Active N-air lands in `0x18` (`LandingAir`); genuine `FallSpecial (0x10)` via Up-B lands in `0x19` (`LandingFallSpecial`, bit-exact).
  - Active `DamageFly (0x45)` hitstun blocks `X`/`L` while `L` teching (`0x60` Passive) remains intact through `off = -1`.
  - Ledge-grab transitions are guarded by `!isAttachCliff` (verified on Kirby grabbing ledge into `CliffWait (0x75)` with 4 `Fly` jumps remaining).

### Wavelands, Ledgedashes & Air-Dodge Item Grabs
- **Bowser FD Short-Hop wavelands:** `down_right` (`off_-3 / -2 / -1`) -> `WAVELAND`, `mot_x = 2.67618`; `horiz_right` (`off_-2 / -1`) -> `WAVELAND`, `mot_x = 2.79000` (matches Legacy 3.1.5 waveland speed); `upward` (`off_-1`) -> `AIRBORNE` (avoids Stock 3.2.1 forced landing).
- **Fox Battlefield Platform wavelands:** `horiz_left` (`off_-2 / -1`) -> `WAVELAND`, `mot_x = -2.79000`, `x_end = -56.0`; `down_left` (`off_-3 / -2 / -1`) -> `WAVELAND`, `mot_x = -2.65254`, `x_end = -56.0`.
- **Stage & fighter torture coverage:** Yoshi's Story slopes (Fox, Yoshi, Peach, Lucas), Smashville moving platform (Fox), Ice Climbers, Charizard, Luigi, Squirtle, and Olimar all waveland cleanly on `off = -1`.
- **Untouched Stock 3.2.1 paths:** FD ground wavedashes (`ea = 0`), rising `EscapeAir (vy > 0)`, and late air-dodge landings (`RA-Bit[16] == 1`) are bit-exact to Stock 3.2.1 (zero double-boost).
- **Ledgedashes (7 fighters, 186 cases across `horiz` / `shallow` / `45deg`):** Verified across Diddy Kong, Marth, Fox, Peach, Link, Toon Link, and Sheik. `PPlusItemGrabFix.rel` alone has **0 diffs** against Stock 3.2.1 (`0/186` cases across `ea_count`, `lfs_f`, `lx`, `dx0`, `dx1`, `end_x`); `PPlusWavelandFix.rel + PPlusItemGrabFix.rel` together has **0 diffs** against `PPlusWavelandFix.rel` alone (`0/186`), preserving exact Stock 3.2.1 ledgedash timings while restoring Legacy `3.10 * 0.9^k` slide speed on `ea >= 1` ledgedashes (e.g. Diddy/Marth `dx1: 2.391 -> 2.670`, Fox/Link/Toon Link/Sheik `2.351 -> 2.630`, Peach `2.311 -> 2.590`).
- **Air-dodge item grabs & AGT (`PPlusItemGrabFix.rel`, standalone & composed across 5 item fighters):** Verified in Dolphin against verbatim 3.1.5 `Physics.asm`, Stock 3.2.1, `PPlusWavelandFix.rel` alone, `PPlusItemGrabFix.rel` alone, and both composed across Peach (Turnip), Diddy Kong (Banana), Link (Bomb), Toon Link (Bomb), and R.O.B. (Gyro). Restores rising (`vy > 0`) upward/diagonal away-grabs missed by both Stock 3.2.1 and `PPlusWavelandFix.rel` alone (Peach `d=6` `L_up`/`L_up_rt` + drift, Diddy `d=5` `L_up` + drift, Link `d=6` `L_up` + drift) and restores 4/5 falling Frame-0 `P_0` catches downgraded by `PPlusWavelandFix.rel` alone (Diddy `falling d=4 L_up`, Diddy `fall_drift d=5 L_up`, Link `falling d=12 L_up`/`L_up_rt`; Diddy `falling d=4 L_up_rt` still catches cleanly within the 5-frame window matching 3.1.5, with `0` catches lost and `0` same-frame drops across 385 Z-drop cases). Active AGT throws verified bit-exact to Stock 3.2.1 across all 5 fighters (**0/180 diffs** across rising and falling `A+Right`, `A+Up`, and `Z+Right` at every frame offset `dt = 0..5`).

### Zero ECB Changes & Projectiles
- Fox ground-jump ECB bottom lock: exact 10 frames (`[5..14]`), identical to Stock 3.2.1.
- Knuckles BF apex (`37.86822`) and Lucas DJC (`0.0000` delta): bit-exact to Stock 3.2.1.
- **Projectiles (`22/22` across 8 fighters):** Fox, Falco, Mario, Samus, Diddy Kong, Link, Peach, and Snake match Stock Project+ 3.2.1 to 4 decimal places (`0` diffs) with `0` new origin-spawn bugs.
