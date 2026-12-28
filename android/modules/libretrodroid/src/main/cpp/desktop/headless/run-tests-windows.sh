#!/usr/bin/env bash
# NeoBandit: the engine with Direct3D 11 and 12, in Git Bash on Windows:
#   run-tests-windows.sh FOLDER_OF_THE_BUILD FOLDER_OF_THE_CORES RESULTS_FOLDER
# Every filter, compared with one another, and what a core can do. Windows' own checks run too, where they're
# installed (the optional feature "Graphics Tools"). PICTURES: a folder with OpenGL's, from run-tests.sh, to compare too.
set -uo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
BUILD="$(realpath "$1")" CORES="$(realpath "$2")"
mkdir -p "$3" && cd "$3" || exit 1
PYTHON="$(command -v python3 || command -v python)"
failures=0
fail() { echo "FAIL  $1"; failures=$((failures + 1)); }

"$PYTHON" "$HERE/testroms/make_nes.py" test.nes
for name in test hardware hardware-bigger wide; do head -c 100 /dev/zero > "$name.bin"; done

# NAME API ARGUMENTS
check() {
    local name="$1, Direct3D $2" log="$1-$2.log"
    ${RUN_WITH:-} "$BUILD/lemuroid-headless.exe" --direct3d "$2" --system . --saves . --expect-picture "${@:3}" > "$log" 2>&1
    local status=$?
    if [[ $status != 0 ]]; then fail "$name: exit code $status"; tail -5 "$log"
    elif grep "Direct3D check: " "$log"; then fail "$name: Direct3D's checks"
    elif [[ $1 != *crashed* ]] && grep "^E/" "$log"; then fail "$name: errors"
    else echo "ok    $name"; fi
}

for api in 11 12; do
    for shader in default crt lcd sharp cut cut2 cut3 scale2x; do
        check "$shader" $api --core "$CORES/fceumm_libretro.dll" --game test.nes --frames 60 --shader $shader --immersive --screenshot "$shader-$api.ppm"
        for other in "$shader-11.ppm" ${PICTURES:+"$PICTURES/$shader-opengl.ppm"}; do
            "$PYTHON" "$HERE/samepicture.py" "$other" "$shader-$api.ppm" || fail "$shader, Direct3D $api: another picture"
        done
    done
    CORE=(--core "$BUILD/lemuroid-test-core.dll" --frames 100)
    check "16 bits" $api "${CORE[@]}" --game test.bin --new-shader 30:cut3
    check "minimized" $api "${CORE[@]}" --game test.bin --frames 600 --minimized
    check "new shape" $api "${CORE[@]}" --game wide.bin --expect-shape 4
done
for speed in 1 4; do
    for game in hardware hardware-bigger; do check "$game x$speed" 11 "${CORE[@]}" --game $game.bin --speed $speed --shader cut3 --new-shader 30:default; done
done
# Only this one can be told to crash.
check "crashed driver" 12 "${CORE[@]}" --game test.bin --lose-graphics 60

[[ $failures == 0 ]] && echo "all checks passed"
exit $((failures > 0))
