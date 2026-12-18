"""TRINKET's pack against the bases it needs: every name the pack's code imports is a base function declared in the
card header (no library routine: the base offers no division), and the card carries the marks that keep a base before
65 from loading it (a drum engine that sounds, base 63; more values, base 65).

    python3 -I examples/trinket/tests/trinket_imports.py      (after tools/pack_build.py build3 has written build/)
"""

import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import module_build  # noqa: E402

failures = 0
obj = os.path.join(ROOT, "build", "trinket.cpp.o")
table = subprocess.run([module_build.tool("bfin-elf-objdump"), "-t", obj], capture_output=True, text=True, check=True).stdout
needed = sorted({l.split()[-1] for l in table.splitlines() if "*UND*" in l})
header = open(os.path.join(ROOT, "module", "build_r6e_card.h")).read()
for name in needed:
    if name == "op1f_card_trinket":
        continue
    if not re.search(r'OP1F_NAMED\("%s"\)' % re.escape(name), header):
        print("FAIL: imports %s, which the base does not offer" % name)
        failures += 1
card = open(os.path.join(HERE, "..", "trinket_card.s")).read()
for mark in ("op1f_drum_voices_1", "op1f_more_1", "op1f_drum_engine_1"):
    if mark not in card:
        print("FAIL: the card does not name %s" % mark)
        failures += 1
print("imports: %s" % " ".join(needed))
print("%d failures" % failures)
sys.exit(1 if failures else 0)
