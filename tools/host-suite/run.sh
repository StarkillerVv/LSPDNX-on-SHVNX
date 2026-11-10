#!/usr/bin/env bash
# LSPDNX host suite — run the deterministic DLS batteries on the
# PC side of the build. Assembles a scratch build dir from the
# tree's CURRENT sources every run (nothing copied is committed),
# compiles with the host g++, runs, and exits nonzero on any
# failure. Usage: tools/host-suite/run.sh
set -euo pipefail

SUITE="$(cd "$(dirname "$0")" && pwd)"
TREE="$(cd "$SUITE/../.." && pwd)"
BUILD="$SUITE/build"

rm -rf "$BUILD"
mkdir -p "$BUILD"

# The units under test, copied fresh so dls.cpp's quoted includes
# resolve against the shim (see shim/core.h) and this suite can
# never drift from the shipped sources.
cp "$TREE/src/dls.cpp" "$TREE/src/dls.h" "$TREE/src/dls_defaults.h" \
   "$TREE/src/dls_mem.h" "$TREE/src/core_types.h" "$BUILD/"

python3 "$SUITE/extract.py" "$TREE/src/dls_mem.cpp" \
    "$BUILD/dls_mem_pure.inc"

CXX="${CXX:-g++}"
"$CXX" -O2 -std=c++17 -Wall -I"$SUITE/shim" -I"$BUILD" -I"$SUITE" \
    "$SUITE/main.cpp" "$BUILD/dls.cpp" -o "$BUILD/host-suite"

"$BUILD/host-suite"
