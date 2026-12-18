"""TRINKET's engine against the integration's reference (git tag trinket-phase2-reference), bit for bit, and a model of
its cycles (tests/trinket_compare.cpp; REEL's reel_compare, for a drum voice).

    python3 -I examples/trinket/tests/trinket_compare.py --bank <banks> [--lives N] [--only host|blackfin|scenario] [--keep DIR]

`host` runs the engine as the computer compiles it against the reference's. `blackfin` runs trinket_render's compiled
Blackfin code, instruction by instruction (tools/bfin_to_c.py, TRANSMISSION's), against the host build, and counts what
it executes. `scenario` is the worst cases: every category's busiest keys with AGE and SPACE at 100, overlapping
gestures on eight voices. Needs the tag, a C++ compiler and, except for `host`, the Blackfin toolchain (docs/build.md).
"""

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
PACK = os.path.dirname(HERE)
ROOT = os.path.dirname(os.path.dirname(PACK))
TAG = "trinket-pack5-reference"
sys.path.insert(0, os.path.join(ROOT, "tools"))


def reference(out, tag):
    os.makedirs(os.path.join(out, "ref"), exist_ok=True)
    for name in ("trinket_core.h", "trinket_map.h", "trinket_tables.h"):
        text = subprocess.run(["git", "-C", ROOT, "show", "%s:examples/trinket/%s" % (tag, name)], capture_output=True, check=True).stdout
        with open(os.path.join(out, "ref", name), "wb") as f:
            f.write(text)


def image(out):
    """trinket.cpp linked on its own: its image, trinket_render's and share's addresses, TkShare's offsets, its code in C++."""
    import module_build
    tool = module_build.tool
    flags = module_build.CXX_FLAGS + ["-I", os.path.join(ROOT, "module")]
    asm, obj, elf = (os.path.join(out, "t." + e) for e in ("s", "o", "elf"))
    subprocess.run([tool("bfin-elf-g++")] + flags + ["-S", os.path.join(PACK, "trinket.cpp"), "-o", asm], check=True)
    subprocess.run([tool("bfin-elf-as"), module_build.CPU, "-o", obj, asm], check=True)
    subprocess.run([tool("bfin-elf-ld"), "--unresolved-symbols=ignore-all", "-Ttext", "0x10000", "-e", "trinket_render", "-o", elf, obj], check=True)
    subprocess.run([tool("bfin-elf-objcopy"), "-O", "binary", elf, os.path.join(out, "t.bin")], check=True)
    symbols = subprocess.run([tool("bfin-elf-objdump"), "-t", elf], capture_output=True, text=True, check=True).stdout
    at = lambda name: next(l.split()[0] for l in symbols.splitlines() if l.split() and l.split()[-1] in (name, "_" + name))
    probe = os.path.join(out, "offsets.cpp")
    with open(probe, "w") as f:
        f.write('#include <stddef.h>\n#include "%s"\nextern "C" const unsigned OFFSETS[] = {offsetof(TkShare, bank), offsetof(TkShare, category),'
                ' offsetof(TkShare, gen), offsetof(TkShare, set), offsetof(TkShare, known), sizeof(TkVoice), sizeof(TkSet)};\n'
                % os.path.join(PACK, "trinket_core.h"))
    text = subprocess.run([tool("bfin-elf-g++")] + flags + ["-Wno-unused-function", "-S", probe, "-o", "-"], capture_output=True, text=True, check=True).stdout
    offsets = [int(v, 0) for v in re.findall(r"\.(?:4byte|long)\s+(\S+)", text)]
    with open(os.path.join(out, "image.h"), "w") as f:
        f.write('#define RENDER 0x%su\n#define SHARE 0x%su\n#define IMAGE_AT 0x10000u\n#define IMAGE "%s"\n'
                % (at("trinket_render"), at("_ZL5share"), os.path.join(out, "t.bin")))
        f.write("enum : unsigned { OFF_BANK = %du, OFF_CATEGORY = %du, OFF_GEN = %du, OFF_SET = %du, OFF_KNOWN = %du, VOICE_BYTES = %du, SET_BYTES = %du };\n"
                % tuple(offsets))
        names = [(int(l.split()[0], 16), l.split()[-1]) for l in symbols.splitlines() if " F .text" in l]
        f.write("static const struct { unsigned at; const char* name; } FUNCTIONS[] = {%s};\n"
                % ", ".join('{0x%xu, "%s"}' % (a, n) for a, n in sorted(names)))
    dis = os.path.join(out, "t.dis")
    with open(dis, "w") as f:
        subprocess.run([tool("bfin-elf-objdump"), "-d", elf], stdout=f, check=True)
    with open(os.path.join(out, "code.inc"), "w") as f:
        subprocess.run([sys.executable, "-I", os.path.join(PACK, "tools", "bfin_to_c.py"), dis], stdout=f, check=True)


def build(out, tag, blackfin=True, at_rest=False):
    reference(out, tag)
    if blackfin:
        image(out)
    else:
        with open(os.path.join(out, "image.h"), "w") as f:
            f.write('#define RENDER 0u\n#define SHARE 0u\n#define IMAGE_AT 0x10000u\n#define IMAGE ""\n'
                    "enum : unsigned { OFF_BANK, OFF_CATEGORY, OFF_GEN, OFF_SET, OFF_KNOWN, VOICE_BYTES = 8896, SET_BYTES = 16 };\n"
                    'static const struct { unsigned at; const char* name; } FUNCTIONS[] = {{0u, ""}};\n')
        with open(os.path.join(out, "code.inc"), "w") as f:
            f.write("static const u32 code_addresses[] = {0};\nstatic void run(u32 pc) { trap(pc); }\n")
    compiler = next(shutil.which(n) for n in ("c++", "clang++", "g++") if shutil.which(n))
    binary = os.path.join(out, "trinket_compare")
    subprocess.run([compiler, "-std=c++11", "-O1", "-w", "-I", out, '-DREF_CORE="%s"' % os.path.join(out, "ref", "trinket_core.h")] + (["-DLIVES_AT_100"] if at_rest else []) + [
                    os.path.join(HERE, "trinket_compare.cpp"), "-o", binary], check=True)
    return binary


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bank", required=True)
    ap.add_argument("--lives", type=int, default=200)
    ap.add_argument("--only", choices=("host", "blackfin", "scenario"))
    ap.add_argument("--keep")
    ap.add_argument("--tag", default=TAG, help="the reference: a tag or commit (default %(default)s)")
    ap.add_argument("--stretch-at-rest", action="store_true", help="every life at STRETCH 100 (against an older STRETCH)")
    a = ap.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        out = os.path.abspath(a.keep) if a.keep else tmp
        os.makedirs(out, exist_ok=True)
        binary = build(out, a.tag, a.only != "host", a.stretch_at_rest)
        code = 0
        for half in ([a.only] if a.only else ["host", "blackfin", "scenario"]):
            code |= subprocess.run([binary, half, str(a.lives), os.path.abspath(a.bank)]).returncode
        sys.exit(code)


if __name__ == "__main__":
    main()
