#!/usr/bin/env bash
# NeoBandit: builds the headless runner, downloads a few of our Linux cores (CoresRelease.VERSION) and
# libretro's 2048, makes the test ROMs and runs every check (pictures, sound, input, states, save memory,
# all shaders on OpenGL ES 2 and 3, and on Vulkan where there is a driver for it; Mesa's lavapipe needs
# no graphics card). Its validation layer, if it's there, finds what a driver lets through. Needs cmake, ninja, python3, curl, unzip and Mesa EGL/GLES.
#
#   android/modules/libretrodroid/src/main/cpp/desktop/headless/run-tests.sh [WORK_DIR]
#
# DESKTOP_GL=1 draws with desktop OpenGL (as on Windows) instead of OpenGL ES.
# SANITIZE=1 builds with AddressSanitizer and UndefinedBehaviorSanitizer (clang), optimised: the speed checks need it.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mkdir -p "${1:-${TMPDIR:-/tmp}/lemuroid-headless}" && cd "${1:-${TMPDIR:-/tmp}/lemuroid-headless}" && pwd)"
BUILD="$WORK/build"
mkdir -p "$WORK/cores" "$WORK/roms" "$WORK/out"

CMAKE_ARGS=(-G Ninja)
[[ "${DESKTOP_GL:-0}" == 1 ]] && CMAKE_ARGS+=(-DLEMUROID_DESKTOP_GL=ON)
if [[ "${SANITIZE:-0}" == 1 ]]; then
    CMAKE_ARGS+=(-DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_COMPILER=clang++
        "-DCMAKE_CXX_FLAGS=-O2 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer")
    export ASAN_OPTIONS=detect_leaks=0
fi
cmake -S "$HERE/.." -B "$BUILD" "${CMAKE_ARGS[@]}" > /dev/null
ninja -C "$BUILD" > /dev/null
RUNNER="$BUILD/lemuroid-headless"

REPO="$HERE/../../../../../../../.."
VERSION="$(sed -nE 's/^ *const val VERSION = "(.+)"$/\1/p' \
    "$REPO/android/modules/retrograde-app-shared/src/main/java/com/swordfish/lemuroid/lib/core/CoresRelease.kt")"
for core in fceumm gambatte mgba 2048 snes9x genesis_plus_gx picodrive mednafen_pce_fast mednafen_wswan \
    pcsx_rearmed; do
    if [[ ! -f "$WORK/cores/${core}_libretro.so" ]]; then
        url="https://github.com/DCXZero/NeoBandit/raw/cores/$VERSION/linux-x86_64-${core}_libretro.so.zip"
        # Only for tests: not one of the app's.
        [[ "$core" == 2048 ]] && url=https://buildbot.libretro.com/nightly/linux/x86_64/latest/2048_libretro.so.zip
        curl -sfL -o "$WORK/cores/$core.zip" "$url"
        unzip -oq "$WORK/cores/$core.zip" -d "$WORK/cores" && rm "$WORK/cores/$core.zip"
    fi
done
python3 "$HERE/testroms/make_nes.py" "$WORK/roms/test.nes"
python3 "$HERE/testroms/make_gb.py" "$WORK/roms/test.gb"
for rom in snes:sfc md:md pce:pce ws:ws psx:exe; do
    python3 "$HERE/testroms/make_${rom%%:*}.py" "$WORK/roms/test.${rom##*:}"
done

failures=0
# Checks run side by side, one per processor, each with its own folder; finish_checks prints them.
CHECKS="$WORK/checks"
rm -rf "$CHECKS" && mkdir -p "$CHECKS"
checks=0
run_check() {
    local dir="$1" name="$2" output; shift 2
    if output=$(LEMUROID_LOG=error "$RUNNER" --system "$dir" --saves "$dir" "$@" 2>&1) && [[ "$output" != *VUID-* && "$output" != *SYNC-HAZARD* ]]; then
        echo "ok    $name" > "$dir/result"
    else
        { echo "FAIL  $name"; echo "$output" | sed 's/^/      /'; } > "$dir/result"
    fi
}
check() {
    checks=$((checks + 1))
    local dir; dir="$CHECKS/$(printf '%03d' "$checks")"
    mkdir "$dir"
    while (( $(jobs -rp | wc -l) >= $(nproc) )); do wait -n; done
    run_check "$dir" "$@" &
}
finish_checks() {
    wait
    cat "$CHECKS"/*/result
    # A check that ended without a result counts as failed too.
    failures=$((failures + checks - $(cat "$CHECKS"/*/result | grep -c '^ok ')))
}

for test in input stretch; do
    if output=$("$BUILD/$test-test" 2>&1); then echo "ok    $test"; else
        echo "FAIL  $test"; echo "$output"; failures=$((failures + 1))
    fi
done

# The test core (testcore.cpp): unusual but allowed behaviour, at normal speed and fast-forward.
TEST=(--core "$BUILD/lemuroid-test-core.so" --frames 120 --expect-picture --expect-audio --expect-fps 50
    --expect-disks 3 --expect-ram "0=1" --expect-ram "1=1" --expect-ram "2=1")
printf 'game' > "$WORK/roms/test.bin"
cp "$WORK/roms/test.bin" "$WORK/roms/refuse.bin"
cp "$WORK/roms/test.bin" "$WORK/roms/hardware.bin"
cp "$WORK/roms/test.bin" "$WORK/roms/hardware-bigger.bin"
cp "$WORK/roms/test.bin" "$WORK/roms/still.bin"
cp "$WORK/roms/test.bin" "$WORK/roms/wide.bin"
printf 'a longer state' > "$WORK/roms/test.bin.long"
check "test core" "${TEST[@]}" --game "$WORK/roms/test.bin"
check "test core, new shape during the game" "${TEST[@]}" --game "$WORK/roms/wide.bin" --expect-shape 4
check "test core, OpenGL ES 2" "${TEST[@]}" --gles 2
check "test core, fast-forward" "${TEST[@]}" --speed 4
PACE=(--core "$BUILD/lemuroid-test-core.so" --game "$WORK/roms/test.bin" --frames 90)
check "max fps, half of the game's" "${PACE[@]}" --max-fps 25
check "max fps, not a whole part of the game's" "${PACE[@]}" --max-fps 40
check "max fps, fast-forward" "${PACE[@]}" --max-fps 120 --speed 4
check "max fps, fast-forward at x8" "${PACE[@]}" --max-fps 60 --speed 8
for speed in 2 4 8; do check "fast-forward's limit, x$speed" "${PACE[@]}" --fast-forward-fps 60 --speed $speed; done
check "fast-forward's limit under a higher one" "${PACE[@]}" --max-fps 144 --fast-forward-fps 60 --speed 4
check "fast-forward's limit leaves normal speed alone" "${PACE[@]}" --max-fps 40 --fast-forward-fps 60
check "max fps, fast-forward's own" "${PACE[@]}" --max-fps 30 --speed 2 --frames 400
check "test core, lost graphics context" "${TEST[@]}" --new-surface 60
check "test core, crashed graphics driver" "${TEST[@]}" --lose-graphics 60
# FinalBurn Neo doesn't check its states: the engine refuses one of another size.
# (Stops before the frame rate changes, so the state check replays the same frames.)
TEST_CORE_NAME="FinalBurn Neo" check "state from another FBNeo version" --core "$BUILD/lemuroid-test-core.so" \
    --frames 50 --check-state --refused-state "$WORK/roms/test.bin.long"
# A core that draws with OpenGL and asks for its framebuffer once: it must stay the same one.
HARDWARE=(--core "$BUILD/lemuroid-test-core.so" --game "$WORK/roms/hardware.bin" --frames 120 --expect-picture)
for start in default cut3 scale2x; do
    check "hardware core, filter changes from $start" "${HARDWARE[@]}" --shader "$start" \
        --new-shader 20:crt --new-shader 30:cut3 --new-shader 40:default --new-shader 50:cut2 --new-shader 100:sharp
    check "hardware core, lost graphics context, $start" "${HARDWARE[@]}" --shader "$start" \
        --new-shader 30:cut2 --new-shader 40:default --new-surface 60
done
# Only the part of the picture beyond the announced size has a second colour.
check "hardware core, picture bigger than announced" --core "$BUILD/lemuroid-test-core.so" \
    --game "$WORK/roms/hardware-bigger.bin" --frames 20 --expect-picture
# A filter changed while the game repeats its picture looks as if it had been on from the start.
STILL=(--core "$BUILD/lemuroid-test-core.so" --game "$WORK/roms/still.bin" --frames 30 --expect-picture)
STILL_NAMES=()
for change in "default cut3 3" "cut3 scale2x 3" "cut3 default 3" "scale2x crt 3" "sharp default 2" "default crt 2"; do
    read -r from to gles <<< "$change"
    for drawing in "--speed 1" "--speed 2" "--skip-duplicates"; do
        name="still picture, filter $from to $to, OpenGL ES $gles, $drawing"
        file="$WORK/out/still-${#STILL_NAMES[@]}"
        rm -f "$file".*
        STILL_NAMES+=("$name")
        check "$name" "${STILL[@]}" --gles "$gles" --shader "$to" $drawing --screenshot "$file.start.ppm"
        check "$name (changed)" "${STILL[@]}" --gles "$gles" --shader "$from" --new-shader "20:$to" \
            $drawing --screenshot "$file.changed.ppm"
    done
done
for game in refuse missing; do
    output=$("$RUNNER" --core "$BUILD/lemuroid-test-core.so" --game "$WORK/roms/$game.bin" 2>&1) && status=0 || status=$?
    if [[ $status == 1 && "$output" == *"error: Cannot"* ]]; then echo "ok    test core, $game game"; else
        echo "FAIL  test core, $game game"; echo "$output"; failures=$((failures + 1))
    fi
done

ALL=(--frames 300 --press 100:a:30 --expect-picture --expect-audio --expect-input --check-state --check-sram)
check "fceumm (NES)" --core "$WORK/cores/fceumm_libretro.so" --game "$WORK/roms/test.nes" "${ALL[@]}"
check "gambatte (GB)" --core "$WORK/cores/gambatte_libretro.so" --game "$WORK/roms/test.gb" "${ALL[@]}"
check "mgba (GB)" --core "$WORK/cores/mgba_libretro.so" --game "$WORK/roms/test.gb" "${ALL[@]}"
# A tap of the touch controls that starts and ends between two frames.
check "touch tap (NES)" --core "$WORK/cores/fceumm_libretro.so" --game "$WORK/roms/test.nes" \
    --frames 150 --tap 100:a --expect-input
# Cheats (only cheats that are on are sent, see LibretroDroid::setCheats): each sets the test ROM's
# save-memory counter. fceumm's cheat replaces reads, so the game's increment stores one more.
check "cheat fceumm (NES raw)" --core "$WORK/cores/fceumm_libretro.so" --game "$WORK/roms/test.nes" \
    --frames 120 --cheat 6000:42 --expect-sram 0=43
check "cheat gambatte (GameShark)" --core "$WORK/cores/gambatte_libretro.so" --game "$WORK/roms/test.gb" \
    --frames 120 --cheat 014200A0 --expect-sram 0=42
check "cheat mgba (GameShark)" --core "$WORK/cores/mgba_libretro.so" --game "$WORK/roms/test.gb" \
    --frames 120 --cheat 014200A0 --expect-sram 0=42
# The other cores' cheats write system RAM (the test ROMs only loop), checked after 60 frames.
check "cheat snes9x (raw)" --core "$WORK/cores/snes9x_libretro.so" --game "$WORK/roms/test.sfc" \
    --frames 60 --cheat 7E0010:42 --expect-ram 10=42
# snes9x copies a cheat into a 256-byte buffer: longer ones are sent in pieces (cheats::codesForCore).
LONG_SNES=$(for i in $(seq 0 19); do printf '7E%04X:42+' $((0x100 + i)); done)
check "cheat snes9x (split long cheat)" --core "$WORK/cores/snes9x_libretro.so" --game "$WORK/roms/test.sfc" \
    --frames 60 --cheat "${LONG_SNES%+}" --cheat "${LONG_SNES//7E01/7E02}7E0010:42" \
    --expect-ram 100=42 --expect-ram 213=42 --expect-ram 10=42
check "cheat genesis_plus_gx (raw)" --core "$WORK/cores/genesis_plus_gx_libretro.so" --game "$WORK/roms/test.md" \
    --frames 60 --cheat FF0010:4242 --expect-ram 10=42 --expect-ram 11=42
check "cheat picodrive (raw)" --core "$WORK/cores/picodrive_libretro.so" --game "$WORK/roms/test.md" \
    --frames 60 --cheat FF0010:4242 --expect-ram 10=42 --expect-ram 11=42
check "cheat mednafen_pce_fast (raw)" --core "$WORK/cores/mednafen_pce_fast_libretro.so" \
    --game "$WORK/roms/test.pce" --frames 60 --cheat 1F0010:42 --expect-ram 10=42
check "cheat mednafen_wswan (raw)" --core "$WORK/cores/mednafen_wswan_libretro.so" --game "$WORK/roms/test.ws" \
    --frames 60 --cheat 00010:42 --expect-ram 10=42
check "cheat pcsx_rearmed (GameShark)" --core "$WORK/cores/pcsx_rearmed_libretro.so" --game "$WORK/roms/test.exe" \
    --frames 60 --cheat "80010010 4242" --expect-ram 10010=42
# 2048 runs without a game. No state check: it seeds its random tiles from the clock.
check "2048 (no game)" --core "$WORK/cores/2048_libretro.so" --frames 200 --press 30:start:5 --press 90:right:5 \
    --expect-picture --expect-input
for shader in default crt lcd sharp cut cut2 cut3 scale2x; do
    for gles in 3 2; do
        check "shader $shader, OpenGL ES $gles" --core "$WORK/cores/fceumm_libretro.so" \
            --game "$WORK/roms/test.nes" --frames 60 --shader "$shader" --gles "$gles" --expect-picture
    done
done

COMPARED=()
rm -f "$WORK"/out/*-opengl.ppm "$WORK"/out/*-vulkan.ppm
# Vulkan: the filters, and each way a core can draw with it (testcorevulkan.cpp).
python3 "$HERE/../../core/graphics/vulkan/makeshaders.py" --check < <("$BUILD/print-shaders") > "$WORK/out/shaders.log" 2>&1 ||
    { echo "FAIL  Vulkan's shaders.inc is older than the shaders"; cat "$WORK/out/shaders.log"; failures=$((failures + 1)); }
python3 "$HERE/../../core/graphics/direct3d/makeshaders.py" --check || failures=$((failures + 1))
if "$RUNNER" --vulkan --core "$BUILD/lemuroid-test-core.so" --game "$WORK/roms/test.bin" --system "$WORK/out" --saves "$WORK/out" \
    --frames 5 > "$WORK/out/vulkan.log" 2>&1; then
    [[ -f /usr/share/vulkan/explicit_layer.d/VkLayer_khronos_validation.json ]] && export VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation \
        VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT
    for shader in default crt lcd sharp cut cut2 cut3 scale2x; do
        check "shader $shader, Vulkan" --vulkan --core "$WORK/cores/fceumm_libretro.so" --game "$WORK/roms/test.nes" \
            --frames 60 --shader "$shader" --immersive --expect-picture --screenshot "$WORK/out/$shader-vulkan.ppm"
        check "shader $shader, OpenGL, to compare" --core "$WORK/cores/fceumm_libretro.so" --game "$WORK/roms/test.nes" \
            --frames 60 --shader "$shader" --immersive --expect-picture --screenshot "$WORK/out/$shader-opengl.ppm"
        COMPARED+=("$shader")
    done
    check "test core, Vulkan" "${TEST[@]}" --vulkan --game "$WORK/roms/test.bin"
    check "test core, crashed driver, Vulkan" "${TEST[@]}" --vulkan --game "$WORK/roms/test.bin" --lose-graphics 60
    # AddressSanitizer keeps what was freed for a while: here it would look like a leak.
    ASAN_OPTIONS="${ASAN_OPTIONS:-}:quarantine_size_mb=1" check "test core, minimized, Vulkan" "${TEST[@]}" --vulkan --game "$WORK/roms/test.bin" --frames 600 --minimized
    check "test core, new shape, Vulkan" "${TEST[@]}" --vulkan --game "$WORK/roms/wide.bin" --expect-shape 4
    for way in "" -commands -semaphores -negotiate1 -negotiate2 -negotiate2-commands -bigger-semaphores -opengl; do
        cp "$WORK/roms/test.bin" "$WORK/roms/hardware$way.bin"
        for speed in 1 4; do
            [[ $way == -opengl ]] || check "Vulkan core$way, x$speed, crashed driver" --vulkan --core "$BUILD/lemuroid-test-core.so" \
                --game "$WORK/roms/hardware$way.bin" --frames 60 --speed "$speed" --lose-graphics 30 --expect-picture
            check "Vulkan core$way, x$speed" --vulkan --core "$BUILD/lemuroid-test-core.so" --game "$WORK/roms/hardware$way.bin" \
                --frames 60 --speed "$speed" --shader cut3 --new-shader 30:default --expect-picture
        done
    done
else
    echo "skip  Vulkan: $(grep -i vulkan "$WORK/out/vulkan.log" | tail -1)"
fi

finish_checks
for i in "${!STILL_NAMES[@]}"; do
    if ! cmp "$WORK/out/still-$i.start.ppm" "$WORK/out/still-$i.changed.ppm"; then
        echo "FAIL  ${STILL_NAMES[$i]}: another picture"; failures=$((failures + 1))
    fi
done

# Every API draws the same: the roundings may be a little different.
for shader in "${COMPARED[@]}"; do
    python3 "$HERE/samepicture.py" "$WORK/out/$shader-opengl.ppm" "$WORK/out/$shader-vulkan.ppm" ||
        { echo "FAIL  shader $shader: Vulkan's picture isn't OpenGL's"; failures=$((failures + 1)); }
done

if (( failures > 0 )); then echo "$failures check(s) failed"; exit 1; fi
echo "all checks passed"
