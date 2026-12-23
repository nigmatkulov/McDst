#!/bin/bash
#
# Merge two McDst files with hadd and check the result.
#
# Usage: test_hadd.sh BUILD_DIR
#   BUILD_DIR: the CMake build directory, or the McDst directory if the
#              Makefile was used
#
# The environment variable HADD can give the path of hadd.

[ $# -eq 1 ] || { echo "usage: $0 BUILD_DIR"; exit 2; }
BUILD_DIR="$(cd "$1" && pwd)" || exit 2
SOURCE_DIR="$(cd "$(dirname "$0")/.." && pwd)"
HADD="${HADD:-hadd}"

# Set here, inside the script: macOS removes DYLD_* variables when it starts a
# system program such as /bin/bash. hadd needs them to find the McDst classes
export LD_LIBRARY_PATH="$BUILD_DIR:$LD_LIBRARY_PATH"
export DYLD_LIBRARY_PATH="$BUILD_DIR:$DYLD_LIBRARY_PATH"
export ROOT_INCLUDE_PATH="$SOURCE_DIR/include:$ROOT_INCLUDE_PATH"
export MCDST="$SOURCE_DIR"

# Programs: in BUILD_DIR (CMake) or in the source tree (Makefile)
CONVERTER="$BUILD_DIR/urqmd2mc"
[ -x "$CONVERTER" ] || CONVERTER="$BUILD_DIR/converters/urqmd2mc"
TEST="$BUILD_DIR/test_mcdst"
[ -x "$TEST" ] || TEST="$BUILD_DIR/tests/test_mcdst"
SAMPLE="$SOURCE_DIR/tests/data/urqmd34.f13"

WORK="$BUILD_DIR/build/test_hadd"
[ -f "$BUILD_DIR/CMakeCache.txt" ] && WORK="$BUILD_DIR/tests/test_hadd"
mkdir -p "$WORK" || exit 1

"$CONVERTER" "$SAMPLE" -o "$WORK/first.mcDst.root" || exit 1
"$CONVERTER" "$SAMPLE" -o "$WORK/second.mcDst.root" || exit 1

"$HADD" -f "$WORK/merged.mcDst.root" \
        "$WORK/first.mcDst.root" "$WORK/second.mcDst.root" > "$WORK/hadd.log" 2>&1
status=$?
cat "$WORK/hadd.log"
if [ $status -ne 0 ]; then
  echo "FAILED: hadd returned $status"
  exit 1
fi
if grep -E "too many bytes|not in sync|Error" "$WORK/hadd.log"; then
  echo "FAILED: hadd reported problems"
  exit 1
fi

# Both the number of events (run header) and of tree entries must double
counts=$("$TEST" --count "$WORK/first.mcDst.root") || exit 1
read -r events entries <<< "$(echo "$counts" | tail -n 1)"
"$TEST" --check-merged "$WORK/merged.mcDst.root" $((2 * events)) $((2 * entries))
