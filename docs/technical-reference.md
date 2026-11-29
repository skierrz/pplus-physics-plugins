# Technical Reference & Verification (`v1.2.0`)

Detailed hook map, binary metadata, and Dolphin verification results for the `v1.2.0` standalone zero-GCT-edit plugins targeting unmodified **Stock Project+ 3.2.1** (`sy_core.rel` v0.6.0, `sora_melee.rel` module ID `27`).

All runtime state lives in plugin `.bss` inside Syringe Heap 60 with zero Brawl memory squatting (no plugin globals stored in unused Brawl RAM or fighter structs) and zero `.pac`, `.rel`, or GCT edits.

## Binary Summary

| Plugin | Source | REL ID | Plugin Meta | Size | SHA-256 |
|---|---|---:|---|---:|---|
| `PPlusWavelandFix.rel` | `pplus_physics/standalone/waveland_fix.cpp` | `0x5022` | `1.2.0` (Syringe `0.6.0`) | 3,744 B | `4617ece1bca6decfa15ff6ef8947d62768be9765c3294bb3dde40c3fdbdd8678` |
| `PPlusItemGrabFix.rel` | `pplus_physics/standalone/item_grab_fix.cpp` | `0x5021` | `1.0.0` (Syringe `0.6.0`) | 2,240 B | `813da3d07b6bff893919a359ecebbf13b380ab071cb884cf0db62cc4c3c5896b` |

## Hook Sites (`sora_melee.rel`, Module ID `27`)

All 11 hook addresses are unhooked in Stock Project+ 3.2.1 and disjoint between the two plugins.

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

### `PPlusItemGrabFix.rel` (3 hooks)

| Address | Function | Purpose |
|---|---|---|
| `0x8077FDCC` | `soStatusModuleImpl::changeStatus` | Pre-`initStatus`: when an empty-handed airborne fighter enters `EscapeAir (0x21)` with `!LA-Bit[4]` and `RA-Basic[0] == 0`, runs Action Entry + Stack 9 (`mask = 5`, `dt = 0.0`) at `P_prev` before Stock 3.2.1's `$80884FD8` teleport moves the fighter. |
| `0x8077FE2C` | `soStatusModuleImpl::changeStatus` | Post-`initStatus`: skips Brawl's `interpretCmd(0, 5)` if `P_prev` already caught an item (preventing same-frame drops via `0x80FADBB4` and keeping `RA-Basic[0] == 1`) or if `curPos == prevPos` (`PPlusWavelandFix` descending path); otherwise resets `RA-Basic[0] = 0` so Stack 9 also checks `P_0` once on Frame 0. |
| `0x80780248` | `soStatusModuleImpl::processFixPosition` | When composed with `PPlusWavelandFix.rel`, resets `RA-Basic[0] = 0` and lets Brawl run Frame-0 `FixPosition` Stack 9 once at `P_0` if `P_prev` did not catch an item (`!LA-Bit[4]`, `!isHaveItem(0)`, `!stop.isStop()`, `RA-Basic[0] == 1`). |

## Live Dolphin Verification (`v1.2.0`)

Verified in deterministic single-core Dolphin against unmodified Stock Project+ 3.2.1 (both plugins composed together and standalone):

### Same-Frame Landing Double-Jump / Multi-Jump (`off = -1`, 25 fighters tested)
- **Standard single-DJ (`0x0C`):** Fox, Falco, Marth, Bowser, Captain Falcon, Diddy Kong, Ganondorf, Luigi, Squirtle, Ice Climbers (with Nana active), Olimar (with 3 active Pikmin), Knuckles, R.O.B., and Snake all escape cleanly into `0x0C` (`sit = 2`) on `off = -1` (neutral, directional drift, tap-jump, fastfall, Battlefield platforms, Yoshi's Story slopes, Smashville moving platform, and BF slide-off) where Stock 3.2.1 forced `0x16` Landing.
- **All 6 multi-jumpers (`0x0D`):** Kirby, Jigglypuff, King Dedede, Meta Knight, Pit, and Charizard all escape cleanly into `0x0D` (`sit = 2`) on Jump, `Down + Jump`, and held Jump into glide.
- **All 5 motion-driven DJC fighters (`0x0C`):** Peach, Yoshi, Mewtwo, Ness, and Lucas enter `0x0C` (`sit = 2`, `anim = 0.0`) with Frame-0/Frame-1 ECB parity matching Stock 3.2.1 `off = -2`, and pass tap-jump and DJC aerials off `off = -1` (Ness, Lucas, and Yoshi also pass `Down + Jump`).
- **Peach Float (`0x11E`) & Mewtwo Hover (`0x120`) on `Down + Jump`:** Verified live against verbatim Project+ 3.1.5 `Source/Project+/Physics.asm`. On `off = -1`, `Down + Jump` lands in `0x16` Landing across true 3.1.5, Stock 3.2.1, and `v1.2.0` (exact same short-hop landing frames: Peach 49, Mewtwo 43; full-hop `off = -1` also lands in `0x16` in all three).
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
- **Rising ledgedashes (Fox, Diddy Kong, Marth):** Zero wall-stalls, rising air-dodges stay on Stock 3.2.1's native path, and Legacy `2.79` speed is restored on 1f horizontal ledgedashes (`Diddy horiz ad7..12: vx = 2.790, dx = +31.47`; `Marth horiz ad9..12: vx = 2.790, dx = +32.91`; `Fox 45deg ad4..5: ea = 0, vx = 2.304, dx = +22.08`).
- **Air-dodge item grabs (`PPlusItemGrabFix.rel`, standalone & composed):** Peach Turnip Z-drop rising `L_up` and descending forward-away `L_right` catch at `P_prev` (Stock 3.2.1 misses both); descending toward `L_left` catches at `P_0` when composed; Diddy Banana simultaneous `off = -1` waveland + grab passes; zero same-frame drops.

### Zero ECB Changes & Projectiles
- Fox ground-jump ECB bottom lock: exact 10 frames (`[5..14]`), identical to Stock 3.2.1.
- Knuckles BF apex (`37.86822`) and Lucas DJC (`0.0000` delta): bit-exact to Stock 3.2.1.
- **Projectiles (`22/22` across 8 fighters):** Fox, Falco, Mario, Samus, Diddy Kong, Link, Peach, and Snake match Stock Project+ 3.2.1 to 4 decimal places (`0` diffs) with `0` new origin-spawn bugs.
