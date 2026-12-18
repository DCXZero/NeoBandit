#!/usr/bin/env bash
# Lemuroid-S: builds the cores we patch (FBNeo, MAME 2003-Plus) for every ABI, packaged like the
# other files of the "cores" branch: <abi>-lib<core>_libretro_android.so.zip.
#
#   scripts/build-patched-cores.sh <work dir> <output dir> [fbneo|mame2003_plus ...]
#
# Needs ANDROID_NDK_HOME (or the NDK below), git and zip. The sources are pinned to the commits
# below and the patches in scripts/core-patches/<core>/ applied on top.
#
# Before moving a pin to a newer commit: check how that version reads and writes its own save files
# (see the "Reference: Core patches" page in Notion) and redo the patches if needed. Never assume
# an old patch still covers everything just because it applies.
set -euo pipefail

FBNEO_REPO=https://github.com/libretro/FBNeo.git
FBNEO_COMMIT=d426fa93977493da2e32303a67f17ddfa8290014
MAME_REPO=https://github.com/libretro/mame2003-plus-libretro.git
MAME_COMMIT=a5b964d727f9079fa15f1e86d4d24fa5e245d094

ABIS=(arm64-v8a armeabi-v7a x86 x86_64)
NDK="${ANDROID_NDK_HOME:-/opt/android-sdk/ndk/27.0.12077973}"
SCRIPTS="$(cd "$(dirname "$0")" && pwd)"

WORK="$(mkdir -p "$1" && cd "$1" && pwd)"
OUT="$(mkdir -p "$2" && cd "$2" && pwd)"
shift 2
CORES=("$@")
if [ ${#CORES[@]} -eq 0 ]; then CORES=(fbneo mame2003_plus); fi

checkout() { # <repo> <commit> <dir> <patch dir>
    if [ ! -d "$3/.git" ]; then git clone -q --filter=blob:none --no-checkout "$1" "$3"; fi
    git -C "$3" fetch -q origin
    git -C "$3" checkout -q -f "$2"
    git -C "$3" clean -qfdx
    for patch in "$4"/*.patch; do git -C "$3" apply --verbose "$patch"; done
}

build() { # <core name> <jni dir>
    local name="$1" jni="$2"
    for abi in "${ABIS[@]}"; do
        echo "== $name $abi"
        rm -rf "$WORK/obj" "$WORK/libs"
        (cd "$jni" && "$NDK/ndk-build" -j"$(nproc)" APP_ABI="$abi" \
            NDK_OUT="$WORK/obj" NDK_LIBS_OUT="$WORK/libs" >"$WORK/$name-$abi.log" 2>&1) ||
            { tail -30 "$WORK/$name-$abi.log"; exit 1; }
        local so="$WORK/${name}_libretro_android.so"
        cp "$WORK/libs/$abi/libretro.so" "$so"
        rm -f "$OUT/$abi-lib${name}_libretro_android.so.zip"
        (cd "$WORK" && zip -q -X -9 "$OUT/$abi-lib${name}_libretro_android.so.zip" "$(basename "$so")")
        rm -f "$so"
    done
    rm -rf "$WORK/obj" "$WORK/libs"
}

for core in "${CORES[@]}"; do
    case "$core" in
        fbneo)
            checkout "$FBNEO_REPO" "$FBNEO_COMMIT" "$WORK/FBNeo" "$SCRIPTS/core-patches/fbneo"
            build fbneo "$WORK/FBNeo/src/burner/libretro/jni"
            ;;
        mame2003_plus)
            checkout "$MAME_REPO" "$MAME_COMMIT" "$WORK/mame2003-plus" "$SCRIPTS/core-patches/mame2003-plus"
            build mame2003_plus "$WORK/mame2003-plus/jni"
            ;;
        *) echo "Unknown core: $core" >&2; exit 1 ;;
    esac
done

(cd "$OUT" && sha256sum ./*.zip | sed 's#  \./#  #')
