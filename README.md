# Project+ 3.2.1 Physics Plugins

Standalone Syringe v0.6.0 C++ `.rel` physics plugins for unmodified **Stock Project+ 3.2.1** (`RSBE01`). Both plugins drop into `/Project+/pf/PLUGINS/` with **zero GCT edits** (`RSBE01.GCT` and `NETPLAY.GCT` stay untouched) and **zero ledgedash regressions**.

## Included Plugins (`v1.2.2`)

Each plugin is independent and uses disjoint hook addresses (12 hooks total). Install either file alone or both together.

| Plugin | Size | What It Fixes |
|---|---:|---|
| **`PPlusWavelandFix.rel`** | 4,040 B | **Last-frame wavelands** (descending air-dodges on the last airborne frame no longer force normal landing), **Frame-1 falling horizontal and shallow wavelands** (keeps `EscapeAir`'s lowered Frame-0 ECB when sweeping into a floor, slope, or platform while preserving tucked-ECB clearance, upward/mid-air ECBs, offstage corner clearances, and the exact 10-frame ground-jump ECB lock), **Legacy `2.79` waveland speed** (without buffing mid-air air-dodge travel), and **same-frame landing double jumps / multi-jumps** (Jump or Tap-Jump on the exact landing frame executes your jump instead of landing lag). |
| **`PPlusItemGrabFix.rel`** | 2,760 B | **Pre-3.2 air-dodge item grabs** across all directions (rising and descending, forward/upward/backward/downward) while keeping clean post-displacement pickups, accurate post-movement `HaveN` placement for the item-pickup glow VFX (`effectID = 53`), zero same-frame drops, an exact 5-frame catch window, and zero ECB/ledgedash side effects. |

> **Peach Float & Mewtwo Hover on `Down + Jump`:** Regular Jump, Tap-Jump, landing-frame DJC aerials, and ground-level Float/Hover out of JumpSquat all work cleanly. Pressing **`Down + Jump` while falling on the exact landing frame** intentionally lands in normal `Landing`, preserving Legacy Project+ 3.1.5 and Stock 3.2.1 behavior (verified live in Dolphin against verbatim 3.1.5 `Physics.asm`). No other fighter overrides `Down + Jump` with a Float/Hover state ahead of `JumpAerial` or `Fly`, so both neutral Jump and `Down + Jump` work on the landing frame across the rest of the roster.

## Download & Install (`v1.2.2`)

Download a bundle from the [Latest Release](https://github.com/skierrz/pplus-physics-plugins/releases/latest) (single parent `.zip` with plain folders inside, no nested zips, no Brawl ISO included). Choose the bundle you want (**Waveland + Landing DJ + Item Grab**, **Waveland + Landing DJ Only**, or **Item Grab Only**) in one of three formats:

1. **Portable Windows Dolphin (`~1.76 GiB`, easiest on Windows)**
   - Extract into its own folder (`portable.txt` keeps any existing Project+ install untouched).
   - Open `Dolphin.exe`, go to **Options -> Configuration -> Paths**, and set **Default ISO** to your Super Smash Bros. Brawl (USA, Rev 2) ISO.
   - Launch **Project+ Offline Launcher**.
2. **Ready-to-Use `sd.raw` (`~1.72 GiB`, Windows / macOS / Linux)**
   - Extract `sd.raw` into its own folder (do not overwrite your normal `sd.raw`).
   - In Project+ Dolphin, open **Options -> Configuration -> Wii -> SD Card Settings**: point **SD Card Path** to the extracted `sd.raw`, tick **Insert SD Card** and **Allow Writes to SD Card**, and **untick "Automatically Sync with Folder"**.
   - Launch **Project+ Offline Launcher**.
3. **Drop-In `.rel` Files Only (`~11-21 KiB`, Wii / manual SD)**
   - Copy `PPlusWavelandFix.rel`, `PPlusItemGrabFix.rel`, or both into `/Project+/pf/PLUGINS/` on your unmodified Stock Project+ 3.2.1 SD card.
   - Leave `/Project+/RSBE01.GCT` and `/Project+/NETPLAY.GCT` untouched.
   - Remove the `.rel` file(s) at any time to return to Stock 3.2.1.

> **Compatibility & Testing Notes:** All verification was run in Dolphin against unmodified Stock Project+ 3.2.1 across all 42 fighters (real Wii console testing has not been run separately, though the Drop-In `.rel` plugins target standard Syringe v0.6.0 on Stock 3.2.1). Do **not** mix these standalone plugins with the older `v1.0.0` experimental Tier 1-3 plugins, as they share hook addresses.

## Documentation

- [Technical Reference & Verification (`v1.2.2`)](docs/technical-reference.md) - hook addresses, REL IDs, binary SHA-256 checksums, and Dolphin test results.
- [Experimental Full-Engine Tiers (`v1.0.0`)](docs/experimental-tiers.md) - earlier Tier 1-3 plugins (`PPlusAirborneFix.rel`, `PPlusCleanEngine.rel`, `PPlusMeleeGround.rel`), paired Base GCT diffs, and why the standalone plugins replaced them.

## Building From Source

Requires Metrowerks CodeWarrior PowerPC (`mwcceppc.exe` / `mwldeppc.exe` 4.2), `elf2rel.exe`, and [BrawlHeaders](https://github.com/Project-Plus-Development-Team/BrawlHeaders) (with `RSBE01.lst`).

```bash
python scripts/build_plugins.py standalone \
  --mwcc-dir /path/to/MWCC4_2 \
  --elf2rel /path/to/elf2rel.exe \
  --brawl-headers /path/to/BrawlHeaders
```

Toolchain paths can also be set through `MWCC_DIR`, `ELF2REL`, and `BRAWL_HEADERS`. Targets: `waveland`, `itemgrab`, `standalone`, `tier1`, `tier2`, `tier3`, `smoke`, `all`. Output `.rel` files are written to `out/`.

## Credits

- **Project+ Development Team** - Project+ 3.2.1, `Physics.asm`, `Memory.asm`, and `BrawlHeaders`.
- **Sammi Husky & Kapedani** - Syringe Core plugin framework.
- **DukeItOut, Eon, Fudgepop01, and Magus** - Project+ physics, directional air-dodge, and ECB research and code.
