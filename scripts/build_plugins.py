#!/usr/bin/env python3
"""Build Project+ 3.2.1 Physics Syringe (.rel) plugins using MWCC 4.2 + elf2rel.

Usage:
    python scripts/build_plugins.py [itemgrab|waveland|standalone|smoke|tier1|tier2|tier3|all] \
        --mwcc-dir <path/to/MWCC4_2> \
        --elf2rel <path/to/elf2rel.exe> \
        --brawl-headers <path/to/BrawlHeaders>

Toolchain paths can also be supplied via environment variables:
    MWCC_DIR, ELF2REL, BRAWL_HEADERS
"""
import argparse
import os
import subprocess
import sys

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PLUGIN_DIR = os.path.join(REPO_ROOT, "pplus_physics")
OUT_DIR = os.path.join(REPO_ROOT, "out")
LCF = os.path.join(PLUGIN_DIR, "rel.lcf")

COMMON_CFLAGS = [
    "-msgstyle", "gcc",
    "-Cpp_exceptions", "off",
    "-RTTI", "off",
    "-c",
    "-proc", "gekko",
    "-nostdinc",
    "-O4,s",
    "-inline", "auto",
    "-fp", "hard",
    "-u", "_prolog",
    "-u", "_epilog",
    "-u", "_unresolved",
    "-enum", "int",
    "-sdata", "0",
    "-sdata2", "0",
    "-func_align", "4",
]

TARGETS = {
    "itemgrab": {
        "name": "PPlusItemGrabFix",
        "rel_id": 0x5021,
        "defines": [],
        "sources": ["standalone/item_grab_fix.cpp"],
    },
    "waveland": {
        "name": "PPlusWavelandFix",
        "rel_id": 0x5022,
        "defines": [],
        "sources": ["standalone/waveland_fix.cpp"],
    },
    "smoke": {
        "name": "PPlusPhysicsSmoke",
        "rel_id": 0x5010,
        "defines": ["-DPHYSICS_TIER=0"],
        "sources": ["source/rel_entry.cpp"],
    },
    "tier1": {
        "name": "PPlusAirborneFix",
        "rel_id": 0x5011,
        "defines": ["-DPHYSICS_TIER=1"],
        "sources": [
            "source/rel_entry.cpp",
            "source/hooks_trampolines.cpp",
            "source/physics_core.cpp",
        ],
    },
    "tier2": {
        "name": "PPlusCleanEngine",
        "rel_id": 0x5012,
        "defines": ["-DPHYSICS_TIER=2"],
        "sources": [
            "source/rel_entry.cpp",
            "source/hooks_trampolines.cpp",
            "source/physics_core.cpp",
        ],
    },
    "tier3": {
        "name": "PPlusMeleeGround",
        "rel_id": 0x5013,
        "defines": ["-DPHYSICS_TIER=3"],
        "sources": [
            "source/rel_entry.cpp",
            "source/hooks_trampolines.cpp",
            "source/physics_core.cpp",
        ],
    },
}


def run(cmd):
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.stdout:
        print(res.stdout, end="")
    if res.stderr:
        print(res.stderr, end="", file=sys.stderr)
    if res.returncode != 0:
        raise RuntimeError(f"Command failed ({res.returncode}): {' '.join(cmd)}")


def build_target(key, mwcc, mwld, elf2rel, bh):
    cfg = TARGETS[key]
    name = cfg["name"]
    build_dir = os.path.join(OUT_DIR, "obj", key)
    os.makedirs(build_dir, exist_ok=True)
    os.makedirs(OUT_DIR, exist_ok=True)

    includes = [
        os.path.join(PLUGIN_DIR, "include"),
        "-",
        os.path.join(bh, "PowerPC_EABI_Support", "Runtime", "Inc"),
        os.path.join(bh, "Brawl", "Include"),
        os.path.join(bh, "nw4r", "include"),
        os.path.join(bh, "OpenRVL", "include"),
        os.path.join(bh, "OpenRVL", "include", "MetroTRK"),
        os.path.join(bh, "OpenRVL", "include", "revolution"),
        os.path.join(bh, "OpenRVL", "include", "RVLFaceLib"),
        os.path.join(bh, "OpenRVL", "include", "stl"),
        os.path.join(bh, "std", "Include"),
        os.path.join(bh, "utils", "include"),
    ]
    inc_flags = [f"-I{inc}" for inc in includes]
    mapfile = os.path.join(bh, "RSBE01.lst")

    objs = []
    rt_src = os.path.join(bh, "PowerPC_EABI_Support", "Runtime", "Src", "global_destructor_chain.c")
    if os.path.exists(rt_src):
        rt_obj = os.path.join(build_dir, "global_destructor_chain.o")
        run([mwcc] + COMMON_CFLAGS + inc_flags + [rt_src, "-o", rt_obj])
        objs.append(rt_obj)

    for rel_src in cfg["sources"]:
        src = os.path.join(PLUGIN_DIR, rel_src)
        obj = os.path.join(build_dir, os.path.splitext(os.path.basename(rel_src))[0] + ".o")
        run([mwcc, "-lang=c++"] + COMMON_CFLAGS + cfg["defines"] + inc_flags + [src, "-o", obj])
        objs.append(obj)

    elf_path = os.path.join(OUT_DIR, f"{name}.elf")
    map_path = os.path.join(OUT_DIR, f"{name}.map")
    rel_path = os.path.join(OUT_DIR, f"{name}.rel")

    run([mwld] + objs + ["-lcf", LCF, "-r1", "-fp", "hard", "-m", "_prolog", "-g", "-Map", map_path, "-o", elf_path])
    run([elf2rel, "-i", elf_path, "-s", mapfile, "-o", rel_path, "--rel-id", str(cfg["rel_id"])])

    size = os.path.getsize(rel_path)
    print(f"OK: {rel_path} ({size} bytes, rel_id=0x{cfg['rel_id']:X})")
    return rel_path


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument(
        "target",
        nargs="?",
        default="all",
        choices=["itemgrab", "waveland", "standalone", "smoke", "tier1", "tier2", "tier3", "all"],
    )
    p.add_argument("--mwcc-dir", default=os.environ.get("MWCC_DIR", ""))
    p.add_argument("--elf2rel", default=os.environ.get("ELF2REL", ""))
    p.add_argument("--brawl-headers", default=os.environ.get("BRAWL_HEADERS", ""))
    args = p.parse_args()

    if not args.mwcc_dir or not args.elf2rel or not args.brawl_headers:
        raise SystemExit("Provide --mwcc-dir, --elf2rel, and --brawl-headers (or set MWCC_DIR, ELF2REL, BRAWL_HEADERS).")

    mwcc = os.path.join(args.mwcc_dir, "mwcceppc.exe")
    mwld = os.path.join(args.mwcc_dir, "mwldeppc.exe")
    for req in (mwcc, mwld, args.elf2rel, os.path.join(args.brawl_headers, "RSBE01.lst")):
        if not os.path.isfile(req):
            raise SystemExit(f"Missing required toolchain file: {req}")

    if args.target == "all":
        keys = ["itemgrab", "waveland", "tier1", "tier2", "tier3"]
    elif args.target == "standalone":
        keys = ["itemgrab", "waveland"]
    else:
        keys = [args.target]

    for k in keys:
        build_target(k, mwcc, mwld, args.elf2rel, args.brawl_headers)


if __name__ == "__main__":
    main()
