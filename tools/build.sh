#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
export DEVKITPRO=$(cygpath -u "$TD_DKP")
export DEVKITPPC="$DEVKITPRO/devkitPPC"
export PATH="$DEVKITPPC/bin:$DEVKITPRO/tools/bin:/usr/bin:$PATH"
out=$(cygpath -u "$TD_OUT")
cd "$root"
export TMPDIR="$out" TEMP="$out" TMP="$out"
powerpc-eabi-cmake -S "$root" -B "$out" -G Ninja \
    "-DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/WiiU.cmake" \
    "-DXBOXRECOMP_DIR=$(cygpath -u "$TD_UP")" "-DGUEST_DIR=$(cygpath -u "$TD_GEN")" "-DXR_ROOT=$(cygpath -u "$TD_XR")" \
    "-DTD_HLE=$TD_HLE" "-DLAN_HOST=${TD_HOST:-}" -DCMAKE_C_COMPILER_FORCED=TRUE
cmake --build "$out" --target packages -j "$TD_JOBS"
