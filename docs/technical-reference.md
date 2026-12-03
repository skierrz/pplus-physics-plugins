# Technical Reference & Verification (`v1.2.2`)

Detailed hook map, binary metadata, and Dolphin verification results for the `v1.2.2` standalone zero-GCT-edit plugins targeting unmodified **Stock Project+ 3.2.1** (`sy_core.rel` v0.6.0, `sora_melee.rel` module ID `27`).

All runtime state lives in plugin `.bss` inside Syringe Heap 60 with zero Brawl memory squatting (no plugin globals stored in unused Brawl RAM or fighter structs) and zero `.pac`, `.rel`, or GCT edits.

## Binary Summary

| Plugin | Source | REL ID | Plugin Meta | Size | SHA-256 |
|---|---|---:|---|---:|---|
| `PPlusWavelandFix.rel` | `pplus_physics/standalone/waveland_fix.cpp` | `0x5022` | `1.2.1` (Syringe `0.6.0`) | 4,040 B | `f57db569f4c9067dd3790bfcc339cce472665f334e67e867e0508769de1265d3` |
| `PPlusItemGrabFix.rel` | `pplus_physics/standalone/item_grab_fix.cpp` | `0x5021` | `1.2.0` (Syringe `0.6.0`) | 2,760 B | `fd3bbd56d14dba973b25b0e223f24b7db431fdccb6301c8124d973fe80a428fe` |

## Hook Sites (`sora_melee.rel`, Module ID `27`)

All 12 hook addresses are unhooked in Stock Project+ 3.2.1 and disjoint between the two plugins.

### `PPlusWavelandFix.rel` (8 hooks)

| Address | Function | Purpose |
|---|---|---|
| `0x8070F7D4` | `StageObject::processUpdate` | Fighter-only pre-`execStatus` pass: when airborne and descending (`vy <= 0.0`), checks `EscapeAir (0x21)` ahead of movement/landing and enables soft-platform passable check (`setPassableCheck(1, 0)`). Rising air-dodges (`vy > 0.0`) and ground wavedashes stay untouched on Stock 3.2.1. |
| `0x8070F7F8` | `StageObject::processUpdate` | Holds Frame-0 `EscapeAir` `anim = 0.0` (`motion + 0x164 |= 8`, `model->clearSetUpMtx()`) for exact 49-frame duration (`[0.0..48.0]`) and Frame 4-29 intangibility. |
| `0x8070FC98` | `StageObject::processUpdate` | Post-`ground.update()`: floor-verified lower-only Frame-0 ECB guard on pre-moved descending `EscapeAir`. Keeps `EscapeAir`'s natural Frame-0 ECB only when `delta.y <= 0.0f`, `curBottomY < prevBottomY + delta.y`, and `stRayCheck` (`0x809326D8`, including passable platforms) confirms the swept bottom path (`prevBottom -> curBottom`) hits an upward-facing floor, slope, or platform (`ny > 0` and `ny^2 > 0.35 * (nx^2 + ny^2)`). Preserves `curDiamond = prevDiamond + (dx, dy)` everywhere else (tucked-ECB fighters such as Mewtwo/Kirby/Peach/Yoshi, upward air-dodges, mid-air travel, and offstage ledge-corner clearances such as Ganondorf/King Dedede). |
| `0x8070FE50` | `StageObject::processMapCorrection` | Pre-`situation.update()`: fires only when an airborne fighter just touched floor (`isTouch(8, 0) && !isAttachCliff && !isStop && status != EscapeAir`). Runs Brawl's `statusCheckTransition` allowlisted strictly to `JumpAerial (0x0C)` and `Fly (0x0D)` before jump counts reset, reusing Stock 3.2.1's `$8086BE60` and `$8086C28C`+`$8086C2E8` hooks. For motion-driven DJC fighters, restores `prevY`, clears floor contact via `$80132BA0(acc, 0)`, and restores `curDiamond = prevDiamond + (dx, 0)` (zero Frame-0 ECB lift). |
| `0x8070FE68` | `StageObject::processMapCorrection` | Post-`situation.update()`: when landing from `EscapeAir` after `>= 1` airborne frames while directional drift is still active (`!RA-Bit[16]`), multiplies `stopEnergy.vx` by `10/9` to undo Stock 3.2.1's extra `0.9x` decay (restoring Legacy `3.10 * 0.9^k` on wavelands and 1f horizontal ledgedashes without buffing mid-air travel). |
| `0x8077F194` | `soStatusModuleImpl::checkTransition` | Allowlists `ST_ESCAPE_AIR (0x21)` in mode 1 (`0x8070F7D4`), or `ST_JUMP_AERIAL (0x0C)` / `ST_FLY (0x0D)` in mode 2 (`0x8070FE50`). |
| `0x8077F23C` | `soStatusModuleImpl::checkTransition` | Defers buffered input-log transitions to `Process_FixPosition` during pre-move and landing-rescue passes. |
| `0x80884F3C` | `EscapeAir::initStatus` | On the descending pre-move path (mode 1 only), replays Brawl's `RA-Bit[18]/[19]` damage/tumble flag checks and jumps to `0x80885024`, bypassing Stock 3.2.1's `$80884FD8` FixPosition teleport without editing the GCT. |

### `PPlusItemGrabFix.rel` (4 hooks)

| Address | Function | Purpose |
|---|---|---|
| `0x8077FDCC` | `soStatusModuleImpl::changeStatus` | Pre-`initStatus`: when an empty-handed airborne fighter enters `EscapeAir (0x21)` with `!LA-Bit[4]` and `RA-Basic[0] == 0`, calls `soItemManageModule::pickupItem(0, 0xFFFFFFFF, 1, 0)` directly at `P_prev` before Stock 3.2.1's `$80884FD8` displacement. If an item is caught (`isHaveItem(0) != 0`), latches `LA-Bit[4]` (`0x12000004`) and calls `soControllerModule::resetTrigger()` (exact mirror of Stack 9 `0x80FADA44`). Never calls `animCmdInterpret` early, so `ActionMain`, subactions, ECBs, and ledgedash raycasts are untouched. |
| `0x80780248` | `soStatusModuleImpl::processFixPosition` | Frame-0 post-`Process_Update` (`m_isChanged != 0`): when an empty-handed airborne fighter is in `EscapeAir (0x21)` with `!LA-Bit[4]` and `RA-Basic[0] == 1` (composed with `PPlusWavelandFix.rel` descending pre-move), calls `pickupItem(0, 0xFFFFFFFF, 1, 0)` directly at `P_0` and latches `LA-Bit[4]` + `resetTrigger()` on catch. Never modifies `m_isChanged` or triggers extra `interpretCmd` ticks. |
| `0x80844F74` | `Fighter::notifyHaveItem` | While inside Hooks 1/2 (`g_igSuppressAcc == acc`), suppresses the early `soEffectModule::req(53, HaveN, ...)` call that would otherwise spawn the one-shot item-pickup glow at the stale pre-displacement `HaveN` pose, and records `(acc, nodeId)` in a fixed 8-slot `.bss` table. Leaves `sound.playSE(8109)` and all other item-pickup handling untouched. |
| `0x80710988` | `StageObject::processFixCamera` | Right before Brawl's own `soModelModule::setUpMtxFinal()` (and before `effect.update()`): uses a 4-instruction fast path when no pickup glow is pending (`g_igPendingCount == 0`). When this fighter has a pending entry, clears any stale partial bone cache (`clearSetUpMtx()`), runs `setUpMtxFinal()` once (skipping Brawl's duplicate call), and emits `effectID = 53` once at the final post-movement `HaveN` world pose (including grounded `LandingFallSpecial` `HaveN` on Frame-1 waveland-catches). |

## Live Dolphin Verification (`v1.2.2`)

Verified in deterministic single-core Dolphin against unmodified Stock Project+ 3.2.1 and `v1.2.1` (both plugins composed together and standalone):

### Full 42-Fighter Roster Sweep (`2,873` cases)
- Tested every playable fighter on the Project+ 3.2.1 CSS (`42/42`) across Final Destination short-hop wavelands, FD fastfall wavelands, Battlefield side platforms, rising and descending ledgedashes, low-offstage descending corner recoveries and tethers, and `off_-1`/`-2` DJ, Nair+L, and Z-input edge cases.
- **`0` waveland, ledgedash, corner, or tether regressions** vs `v1.2.1` across all `2,791` matched-baseline comparisons (`2,472` bit-exact matches + **`318` Frame-1 (`ea = 0`) falling waveland wins** + `1` benign Sonic `Nair+L` `Landing`/`LandingAir` state diff on `land_f = 36`; `0` corner/tether diffs across all 31 fighters with corner recoveries including Ganondorf, King Dedede, Link, Toon Link, Samus, and Zero Suit Samus; `0` upward air-dodge snap-downs).
- **Same-frame landing double jump (`off = -1`):** **`42/42` fighters rescued** into `JumpAerial (0x0C)` or `Fly (0x0D)` (compared to `3/42` on Stock 3.2.1).

### Same-Frame Landing Double-Jump / Multi-Jump Details
- **Standard single-DJ (`0x0C`):** Neutral jump, directional drift, tap-jump, fastfall, Battlefield platforms, Yoshi's Story slopes, Smashville moving platform, and BF slide-offs escape cleanly into `0x0C` (`sit = 2`) on `off = -1` (including Ice Climbers with Nana active and Olimar with 3 active Pikmin).
- **All 6 multi-jumpers (`0x0D`):** Kirby, Jigglypuff, King Dedede, Meta Knight, Pit, and Charizard escape cleanly into `0x0D` (`sit = 2`) on Jump, `Down + Jump`, and held Jump into glide.
- **All 5 motion-driven DJC fighters (`0x0C`):** Peach, Yoshi, Mewtwo, Ness, and Lucas enter `0x0C` (`sit = 2`, `anim = 0.0`) with Frame-0/Frame-1 ECB parity matching Stock 3.2.1 `off = -2`, and pass tap-jump and DJC aerials off `off = -1` (Ness, Lucas, and Yoshi also pass `Down + Jump`).
- **Peach Float (`0x11E`) & Mewtwo Hover (`0x120`) on `Down + Jump`:** Verified live against verbatim Project+ 3.1.5 `Source/Project+/Physics.asm`. On `off = -1`, `Down + Jump` lands in `0x16` Landing across true 3.1.5, Stock 3.2.1, and `v1.2.2` (exact same short-hop landing frames: Peach 49, Mewtwo 43; full-hop `off = -1` also lands in `0x16` in all three).
- **Guardrails & non-regression:**
  - `0` diffs on `off = -2` (mid-air descending DJ) and `off = +0` (already grounded `0x16`).
  - Zero-jumps-left guardrails land in `0x16` on Fox, Kirby (all 5 `Fly` jumps spent), and Peach.
  - Active N-air lands in `0x18` (`LandingAir`); genuine `FallSpecial (0x10)` via Up-B lands in `0x19` (`LandingFallSpecial`, bit-exact).
  - Active `DamageFly (0x45)` hitstun blocks `X`/`L` while `L` teching (`0x60` Passive) remains intact through `off = -1`.
  - Ledge-grab transitions are guarded by `!isAttachCliff` in `0x8070FE50`; offstage ledge and corner recoveries across the 42-fighter sweep record `0` regressions.

### Wavelands, Slopes, Ledgedashes, Item Grabs & Pickup VFX
- **Bowser FD Short-Hop wavelands:** `horiz_right` (`off_-2 / -1`) -> Frame-1 `WAVELAND` (`ea = 0`), `mot_x = 2.79000`; `down_right` (`off_-3 / -2 / -1`) -> `WAVELAND`, `mot_x = 2.67618`; `upward` (`off_-1`) -> `AIRBORNE` (avoids Stock 3.2.1 forced landing and avoids snap-down).
- **Fox Battlefield Platform wavelands:** `horiz_left` (`off_-2 / -1`) -> Frame-1 `WAVELAND` (`ea = 0`), `mot_x = -2.79000`, `x_end = -56.0`; `down_left` (`off_-3 / -2 / -1`) -> `WAVELAND`, `mot_x = -2.65254`, `x_end = -56.0`.
- **Extended stage geometry (`628` cases):** Dream Land, Yoshi's Story steep slopes, Battlefield slide-offs, and varied ECB archetypes record **`73` Frame-1 (`ea = 0`) wins** vs `v1.2.1` (including uphill Yoshi's Story slopes) with **`0` regressions**.
- **Untouched Stock 3.2.1 paths:** FD ground wavedashes (`ea = 0`), rising `EscapeAir (vy > 0)`, and late air-dodge landings (`RA-Bit[16] == 1`) are bit-exact to Stock 3.2.1 (zero double-boost).
- **Ledgedashes (`7` fighters, `186` cases across `horiz` / `shallow` / `45deg`):** Verified across Diddy Kong, Marth, Fox, Peach, Link, Toon Link, and Sheik. `PPlusItemGrabFix.rel` (`1.2.0`) alone has **0 diffs** against Stock 3.2.1 (`0/186` cases across `ea_count`, `lfs_f`, `lx`, `dx0`, `dx1`, `end_x`). Composed with `PPlusWavelandFix.rel` (`1.2.1`), preserves exact Stock 3.2.1 rising ledgedash timings while restoring Legacy `3.10 * 0.9^k` slide speed on `ea >= 1` ledgedashes (e.g. Diddy/Marth `dx1: 2.391 -> 2.670`, Fox/Link/Toon Link/Sheik `2.351 -> 2.630`, Peach `2.311 -> 2.590`).
- **Air-dodge item grabs, concurrency & AGT (5 item fighters):** Verified across Peach (Turnip), Diddy Kong (Banana), Link (Bomb), Toon Link (Bomb), and R.O.B. (Gyro) both standalone and composed with `PPlusWavelandFix.rel`:
  - Concurrent waveland + item grab torture on FD and Battlefield platforms: **`176` cases, `92` catches, `0` same-frame drops, `29` Frame-1 waveland wins (`15` on active item catches) vs `v1.2.1`, `0` regressions**.
  - Z-drop catch suite (`385` Z-drop cases; `401` cases total including Diddy `P_0`-toward sweeps): **`0` diffs vs `v1.2.1`** both composed and standalone (**`+8` catches restored / `0` lost** vs Stock 3.2.1, **`0` same-frame drops**).
  - Active AGT throws (`180` cases across rising/falling `A+Right`, `A+Up`, and `Z+Right` at `dt = 0..5`): **`0/180` diffs vs Stock 3.2.1** both composed and standalone.
- **Item-pickup glow VFX placement (`effectID = 53`):** Inspected live `g_ecMgr` (`0x805A0148`) world coordinates across Diddy Kong (Banana) and Peach (Turnip) on rising, descending, and Frame-1 waveland-catch cases (`16/16` composed and `13/13` standalone catches). Confirmed `effectID = 53` spawns once on Frame 0 (`nF0 = 1`, `nF1 = 0`, `0` drops) at the fighter's exact post-movement `HaveN` hand offset to `0.0001` (fixing the stale `P_prev` trail from `v1.2.1`, where `effectID = 53` trailed up to `11.4` units behind on Peach) - including grounded `LandingFallSpecial` `HaveN` on Frame-1 waveland-catches.

### ECB Lock & Projectiles
- Fox ground-jump ECB bottom lock: exact 10 frames (`[5..14]`), identical to Stock 3.2.1.
- Knuckles BF apex (`37.86822`) and Lucas DJC (`0.0000` delta): bit-exact to Stock 3.2.1.
- **Projectiles (`22/22` across 8 fighters):** Fox, Falco, Mario, Samus, Diddy Kong, Link, Peach, and Snake match Stock Project+ 3.2.1 to 4 decimal places (`0` diffs) with `0` new origin-spawn bugs.
