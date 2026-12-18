#!/bin/sh
# Rebuild trinket.pack from src/ and compare it with dist/trinket.pack.
#   OPEN_FIELD=/path/to/open-field sh scripts/build.sh      (run from the root of this repository)
# OPEN_FIELD must be the pinned commit (BUILDING.md) with the open-xy toolchain fetched (open-xy/local/toolchain).
set -e
: "${OPEN_FIELD:?set OPEN_FIELD to an open-field checkout}"
HERE=$(pwd)
OUT=${OUT:-$(mktemp -d)}
python3 -I - "$HERE" "$OUT" <<'PY'
import json, sys
here, out = sys.argv[1], sys.argv[2]
r = json.load(open(here + '/src/recipe.json'))
r['sources'] = [here + '/src/trinket.cpp', here + '/src/trinket_card.s']
json.dump(r, open(out + '/recipe.json', 'w'), indent=1)
PY
(cd "$OPEN_FIELD" &&
 python3 -I tools/pack_build.py card --recipe "$OUT/recipe.json" --out "$OUT/trinket_card.s" &&
 python3 -I tools/pack_build.py build3 --recipe "$OUT/recipe.json" --profile profiles/op1f-1.7.3.json --out "$OUT/trinket.pack")
tail -n +2 "$OUT/trinket_card.s" > "$OUT/card_built.s"
tail -n +2 src/trinket_card.s > "$OUT/card_kept.s"
cmp "$OUT/card_built.s" "$OUT/card_kept.s" && echo "card identical to src/trinket_card.s (below its first line, which names the recipe)"
echo "built:    $(shasum -a 256 "$OUT/trinket.pack" | cut -d' ' -f1)"
echo "released: $(grep ' trinket.pack$' dist/SHA256SUMS.txt | cut -d' ' -f1)"
cmp "$OUT/trinket.pack" dist/trinket.pack && echo "identical to dist/trinket.pack"
