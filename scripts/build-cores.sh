#!/usr/bin/env bash
# NeoBandit: builds a core at its version in scripts/cores.txt, with our patches (scripts/core-patches/<core>), zipped
# like the files of the "cores" branch.
#
#   scripts/build-cores.sh CORE PLATFORM WORK_FOLDER OUTPUT_FOLDER
#
# Platforms: android (every ABI the core has), linux, windows, switch (a static library, as the Switch has no others).
# Xbox uses the Windows files. PPSSPP for Windows needs Visual Studio: .github/workflows/build-cores.yml has it.
# Needs git, zip, cmake, ninja and: android ANDROID_NDK_HOME (28 or newer: older ones don't align to 16 KB), linux gcc 14,
# windows the compiler of desktop/mingw-toolchain.cmake, switch devkitPro.
#
# Before moving FBNeo or MAME 2003-Plus to a newer commit: check how that version reads and writes its own save files
# ("Reference: Core patches" in Notion) and redo the patches if needed. One that applies may still not cover everything.
set -euo pipefail

CORE="$1" PLATFORM="$2"
SCRIPTS="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mkdir -p "$3" && cd "$3" && pwd)"
OUT="$(mkdir -p "$4" && cd "$4" && pwd)"
SOURCE="$WORK/$CORE"
JOBS="$(nproc)"
read -r REPO COMMIT < <(awk -v core="$CORE" '$1 == core {print $2, $3}' "$SCRIPTS/cores.txt") || { echo "Unknown core: $CORE" >&2; exit 1; }

if [[ ! -d "$SOURCE/.git" ]]; then git clone -q --filter=blob:none --no-checkout "$REPO" "$SOURCE"; fi
cd "$SOURCE"
git checkout -q -f "$COMMIT"
if [[ -f .gitmodules ]]; then
    git submodule -q update --init --recursive --depth 1 || git submodule -q update --init --recursive
fi
for patch in "$SCRIPTS/core-patches/${CORE//_/-}"/*.patch; do
    if [[ -f "$patch" ]]; then git apply "$patch"; fi
done
SHORT="$(git rev-parse --short=7 HEAD)"

# Where each one's makefile is, or its CMake target.
MAKE=() DIR=. FILE=Makefile JNI=jni TARGET='' CMAKE=()
case "$CORE" in
    fceumm | genesis_plus_gx | pcsx_rearmed | picodrive | pokemini | vecx) FILE=Makefile.libretro ;;
    gambatte) FILE=Makefile.libretro JNI=libgambatte/libretro/jni ;;
    snes9x) DIR=libretro JNI=libretro/jni ;;
    fbneo) DIR=src/burner/libretro JNI=src/burner/libretro/jni ;;
    gearcoleco) DIR=platforms/libretro JNI=platforms/libretro/jni ;;
    stella) DIR=src/os/libretro JNI=src/os/libretro/jni ;;
    mgba) TARGET=mgba_libretro CMAKE=(-DLIBMGBA_ONLY=ON -DBUILD_LIBRETRO=ON) ;;
    flycast) TARGET=flycast_libretro CMAKE=(-DLIBRETRO=ON) ;;
    ppsspp) TARGET=ppsspp_libretro CMAKE=(-DLIBRETRO=ON) ;;
    azahar) TARGET=azahar_libretro CMAKE=(-DENABLE_LIBRETRO=ON -DENABLE_LTO=OFF) ;;
    melondsds) TARGET=melondsds_libretro ;;
esac
# As libretro builds it.
if [[ "$CORE" == flycast ]]; then
    [[ "$PLATFORM" == switch ]] || CMAKE+=(-DUSE_LIBCDIO=ON)
    [[ "$PLATFORM" == linux || "$PLATFORM" == windows ]] || CMAKE+=(-DUSE_OPENMP=OFF)
fi

pack() { # <file> <name in the zip> <name of the zip>
    local folder
    folder="$(mktemp -d)"
    cp "$1" "$folder/$2"
    (cd "$folder" && zip -q -X -9 "$2.zip" "$2")
    mv -f "$folder/$2.zip" "$OUT/$3.zip"
    # Most cores say which version they are.
    if grep -aq "$SHORT" "$1"; then echo "$3: $SHORT, as the file says"; else echo "$3: built from $SHORT"; fi
}
built() { # <folder> <name>: the newest of its files with that name
    find "$1" -name "$2" -type f -printf '%T@ %p\n' | sort -n | tail -n 1 | cut -d' ' -f2-
}

case "$PLATFORM" in
    android)
        NAME="$CORE"
        ABIS=(arm64-v8a armeabi-v7a x86 x86_64)
        case "$CORE" in
            azahar) ABIS=(arm64-v8a) ;;
            melondsds) ABIS=(arm64-v8a armeabi-v7a x86_64) ;;
            mupen64plus_next) NAME=mupen64plus_next_gles3 JNI=libretro/jni MAKE=(GLES3=1) ;;
        esac
        for abi in "${ABIS[@]}"; do
            BUILD="$WORK/build-$CORE-$abi"
            if [[ -n "$TARGET" ]]; then
                cmake -S . -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release "${CMAKE[@]}" -DANDROID_ABI="$abi" \
                    -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
                    -DANDROID_PLATFORM=android-21 -DANDROID_STL=c++_static -DANDROID_ARM_MODE=arm
                cmake --build "$BUILD" --target "$TARGET" -j "$JOBS"
                library="$(built "$BUILD" "${CORE}_libretro*.so")"
            else
                "$ANDROID_NDK_HOME/ndk-build" -C "$JNI" -j"$JOBS" APP_ABI="$abi" "${MAKE[@]}" NDK_OUT="$BUILD/obj" NDK_LIBS_OUT="$BUILD/libs"
                library="$(built "$BUILD/libs/$abi" 'libretro*.so')"
            fi
            "$ANDROID_NDK_HOME"/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip "$library"
            pack "$library" "${NAME}_libretro_android.so" "$abi-lib${NAME}_libretro_android.so"
        done
        ;;
    linux | windows)
        BUILD="$WORK/build-$CORE-$PLATFORM"
        if [[ "$PLATFORM" == linux ]]; then
            LIBRARY=so STRIP=strip
            export CC="${CC:-gcc-14}" CXX="${CXX:-g++-14}"
            MAKE+=(platform=unix CC="$CC" CXX="$CXX")
            # The computer may have older ones.
            LINK="-static-libgcc -static-libstdc++"
        else
            LIBRARY=dll STRIP=x86_64-w64-mingw32-strip
            # -static: without it they need the compiler's own libraries next to them.
            mkdir -p "$WORK/bin"
            for tool in gcc g++; do
                printf '#!/bin/sh\nexec x86_64-w64-mingw32-%s-posix "$@" -static\n' "$tool" > "$WORK/bin/static-$tool"
                chmod +x "$WORK/bin/static-$tool"
            done
            export PATH="$WORK/bin:$PATH" MSYSTEM=MINGW64
            MAKE+=(platform=win CC=static-gcc CXX=static-g++ AR=x86_64-w64-mingw32-ar WINDRES=x86_64-w64-mingw32-windres)
            CMAKE+=(-DCMAKE_TOOLCHAIN_FILE="$SCRIPTS/../desktop/mingw-toolchain.cmake")
            LINK="-static"
        fi
        if [[ -n "$TARGET" ]]; then
            cmake -S . -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
                -DCMAKE_SHARED_LINKER_FLAGS="$LINK" -DCMAKE_MODULE_LINKER_FLAGS="$LINK" "${CMAKE[@]}"
            cmake --build "$BUILD" --target "$TARGET" -j "$JOBS"
            library="$(built "$BUILD" "${CORE}_libretro.$LIBRARY")"
        else
            make -C "$DIR" -f "$FILE" -j"$JOBS" "${MAKE[@]}"
            library="$(built . "${CORE}_libretro.$LIBRARY")"
        fi
        "$STRIP" --strip-unneeded "$library"
        pack "$library" "${CORE}_libretro.$LIBRARY" "$PLATFORM-x86_64-${CORE}_libretro.$LIBRARY"
        ;;
    switch)
        BUILD="$WORK/build-$CORE-switch"
        if [[ "$CORE" == ppsspp ]]; then TARGET='' DIR=libretro; fi
        if [[ "$CORE" == flycast ]]; then TARGET=combined; fi
        if [[ -n "$TARGET" ]]; then
            cmake -S . -B "$BUILD" -DCMAKE_BUILD_TYPE=Release "${CMAKE[@]}" -DLIBRETRO_STATIC=ON -DLIBRETRO_SUFFIX=_libnx \
                -DCMAKE_TOOLCHAIN_FILE=/opt/devkitpro/cmake/Switch.cmake -DNSWITCH=ON -DCFLAGS=-DHAVE_LIBNX=1 -DCXXFLAGS=-DHAVE_LIBNX=1
            cmake --build "$BUILD" --target "$TARGET" -- -j "$JOBS"
            library="$(built "$BUILD" "${CORE}_libretro_libnx.a")"
        else
            make -C "$DIR" -f "$FILE" -j"$JOBS" platform=libnx
            library="$(built . "${CORE}_libretro_libnx.a")"
        fi
        /opt/devkitpro/devkitA64/bin/aarch64-none-elf-strip --strip-debug "$library"
        pack "$library" "${CORE}_libretro_libnx.a" "switch-${CORE}_libretro_libnx.a"
        ;;
    *) echo "Unknown platform: $PLATFORM" >&2; exit 1 ;;
esac
