#!/usr/bin/env bash
# Checks the ward code outside Unreal (Docs/WARDS_GREYBOX.md). Not a substitute for building in Unreal:
# the stand-in engine in inc/ follows our assumptions about the Unreal API, so it checks logic, not the real API.
#   1. Morpheus/src as one unity file with Unreal's macros, no exceptions or RTTI, warnings as errors.
#   2. The KithCollateral.Ward.* automation tests against a stand-in for the test macros.
#   3. A scripted play of AKCWardVolume, AKCCrowdAgent and the KC.* commands over a fake greybox street.
# Usage: Tools/WardStandIn/run.sh [clang++|g++]
set -euo pipefail
CXX=${1:-clang++}
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
OUT=$(mktemp -d)
trap 'rm -rf "$OUT"' EXIT
M="$ROOT/Morpheus"
K="$ROOT/Source/KithCollateral/KC"

{ echo '#include "ue_macros.h"'; for f in "$M"/src/*.cpp; do echo "#include \"$f\""; done; } > "$OUT/unity.cpp"
echo "== 1. Morpheus as an Unreal-style unity file ($CXX)"
"$CXX" -O2 -std=c++17 -fno-exceptions -fno-rtti -Wall -Wextra -Wshadow -Wundef -Werror \
  -I"$HERE/inc" -I"$M/include" -I"$M/src" -c "$OUT/unity.cpp" -o "$OUT/morpheus.o"
echo "ok"

echo "== 2. KithCollateral.Ward.* tests"
"$CXX" -std=c++17 -fno-exceptions -fno-rtti -Wall -Wextra -Wshadow -Werror -Wno-unused-parameter \
  -I"$HERE/inc" -I"$ROOT/Source/KithCollateral" -I"$M/include" \
  "$K/KCWardLogic.cpp" "$K/Tests/KCWardTests.cpp" "$HERE/run_ue_tests.cpp" "$OUT/morpheus.o" -o "$OUT/ue_tests"
"$OUT/ue_tests"

echo "== 3. Scripted play over a fake greybox street"
"$CXX" -std=c++17 -Wall -Wextra -Wshadow -Wno-unused-parameter -include UEStub.h \
  -I"$HERE/inc" -I"$ROOT/Source/KithCollateral" -I"$M/include" \
  "$K/KCWorldSimSubsystem.cpp" "$K/KCWardVolume.cpp" "$K/KCCrowdAgent.cpp" "$K/KCWardLogic.cpp" "$HERE/play_test.cpp" \
  "$OUT/morpheus.o" -o "$OUT/play_test"
"$OUT/play_test"
