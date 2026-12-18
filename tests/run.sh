#!/bin/sh
# Host tests, on a computer only. They prove logic, never behaviour on an OP-1 Field.
#   OPEN_FIELD=/path/to/open-field sh tests/run.sh                        (the page test: 300 checks)
#   OPEN_FIELD=... TRINKET_BANKS=<out> sh tests/run.sh                    (and the engine and loader tests: needs a library build)
# Run from the root of this repository; needs c++.
set -e
: "${OPEN_FIELD:?set OPEN_FIELD to an open-field checkout}"
T=$(mktemp -d)
c++ -std=c++11 -O1 -DOP1F_HOST -I src/tests -include src/tests/host_paint_pre.h -c "$OPEN_FIELD/module/build_r6b_paint.cpp" -o "$T/paint.o"
c++ -std=c++11 -O1 src/tests/trinket_page_test.cpp "$T/paint.o" -o "$T/page_test"
"$T/page_test"
if [ -n "$TRINKET_BANKS" ]; then
  c++ -std=c++11 -O1 src/tests/trinket_host_test.cpp -o "$T/trinket_test"
  "$T/trinket_test" "$TRINKET_BANKS"
  c++ -std=c++11 -O1 src/tests/trinket_load_test.cpp -o "$T/load_test"
  "$T/load_test" "$TRINKET_BANKS"
else
  echo "engine and loader tests skipped: set TRINKET_BANKS to a library build's folder (BUILDING.md)"
fi
