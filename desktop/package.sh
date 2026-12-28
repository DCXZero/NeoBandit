#!/usr/bin/env bash
# Makes the downloads: the app, every core, the game database and the readme.
#   desktop/package.sh NEOBANDIT.EXE CORES_FOLDER OUTPUT.zip OUTPUT.exe         Windows: portable, installer
#   desktop/package.sh NEOBANDIT CORES_FOLDER OUTPUT.tar.xz OUTPUT.AppImage     Linux
# One or more outputs. Cores come from libretro's build server and are kept in CORES_FOLDER for the next time.
# The installer needs makensis; the AppImage, mksquashfs. NEOBANDIT_TEST_ICON=ON: with the red icon.
set -euo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
EXE="$(realpath "$1")"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
CORES="$(realpath -m "$2")"
shift 2
[[ $# -gt 0 ]] || { echo "No output given" >&2; exit 1; }
ICON="$([[ "${NEOBANDIT_TEST_ICON:-OFF}" == ON ]] && echo -test || true)"
case "$EXE" in
    *.exe) SYSTEM=windows LIBRARY=dll ;;
    *) SYSTEM=linux LIBRARY=so ;;
esac
export LIBRARY
SERVER="https://buildbot.libretro.com/nightly/$SYSTEM/x86_64/latest"

# The catalog's cores: lines such as {"STELLA", "stella", "Stella", "lib..."}. Desktops have one mupen64plus_next.
mapfile -t names < <(sed -nE 's/^ *\{"[A-Z0-9_]+", "([a-z0-9_]+)", .*_libretro_android\.so"\},$/\1/p' \
    "$REPO/native/shared/src/catalog/systems.cpp" | sed 's/_gles3$//')
[[ ${#names[@]} -ge 28 ]] || { echo "Only ${#names[@]} cores found in the catalog" >&2; exit 1; }

mkdir -p "$CORES" "$WORK/zips"
download() {
    [[ -f "$2/$1_libretro.$LIBRARY" ]] && return
    curl -sfL --retry 4 -o "$3/$1.zip" "$4/$1_libretro.$LIBRARY.zip" && unzip -oq "$3/$1.zip" -d "$2"
}
export -f download
printf '%s\n' "${names[@]}" | xargs -P 8 -I{} bash -c 'download "$@"' _ {} "$CORES" "$WORK/zips" "$SERVER" || true
for name in "${names[@]}"; do
    [[ -f "$CORES/${name}_libretro.$LIBRARY" ]] || { echo "Missing core: $name" >&2; exit 1; }
done

APP="$WORK/NeoBandit"
mkdir -p "$APP/cores" "$APP/data"
for name in "${names[@]}"; do cp "$CORES/${name}_libretro.$LIBRARY" "$APP/cores/"; done
cp "$REPO/modules/lemuroid-metadata-libretro-db/src/main/assets/"{libretro-db.sqlite,covers.txt} "$APP/data/"
cp "$REPO/COPYING" "$APP/LICENSE.txt"
if [[ $SYSTEM == windows ]]; then
    cp "$EXE" "$APP/NeoBandit.exe"
    for text in README THIRD-PARTY-LICENSES; do sed 's/$/\r/' "$REPO/desktop/$text.txt" > "$APP/$text.txt"; done
else
    install -m 755 "$EXE" "$APP/neobandit"
    cp "$REPO/desktop/"{README,THIRD-PARTY-LICENSES}.txt "$APP/"
    # What Qt needs and many systems don't come with.
    mkdir "$APP/lib"
    ldd "$EXE" | awk '$1 ~ /^libxcb-(cursor|icccm|image|keysyms|render-util|shape|util|xkb)\.|^libxkbcommon-x11\./ {print $3}' | xargs -I{} cp -L {} "$APP/lib/"
    [[ -f "$APP/lib/libxcb-cursor.so.0" ]] || { echo "Missing libraries" >&2; exit 1; }
fi

installer() {
    {
        echo '!macro InstalledFiles'
        (cd "$APP" && find . -type f -printf '%P\n' | sort | tr / '\\' | sed 's/.*/    Delete "$INSTDIR\\&"/')
        (cd "$APP" && find . -mindepth 1 -depth -type d -printf '%P\n' | tr / '\\' | sed 's/.*/    RMDir "$INSTDIR\\&"/')
        echo '!macroend'
    } > "$WORK/files.nsh"
    local version
    version="$(sed -nE 's/.*APP_VERSION = "([0-9]+\.[0-9]+)".*/\1/p' "$REPO/desktop/src/updates.h")"
    makensis -V2 -WX "-DAPP=$APP" "-DFILES=$WORK/files.nsh" "-DOUTPUT=$1" "-DVERSION=$version" "-DSIZE=$(du -sk "$APP" | cut -f1)" \
        "-DICON=$REPO/desktop/src/windows/neobandit$ICON.ico" "$REPO/desktop/installer/neobandit.nsi"
}

# A program that opens the disk image after it and starts AppRun there. This one needs no libfuse on the computer.
appimage() {
    local id=io.github.dcxzero.NeoBandit
    curl -sfL --retry 4 -o "$WORK/runtime" https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
    echo "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d  $WORK/runtime" | sha256sum -c --quiet
    cp -r "$APP" "$WORK/appdir"
    ln -s neobandit "$WORK/appdir/AppRun"
    cp "$REPO/desktop/linux/$id.desktop" "$WORK/appdir/"
    cp "$REPO/desktop/resources/app$ICON.png" "$WORK/appdir/$id.png"
    ln -s "$id.png" "$WORK/appdir/.DirIcon"
    mksquashfs "$WORK/appdir" "$WORK/image" -root-owned -noappend -comp zstd -Xcompression-level 19 -b 1M -quiet -no-progress
    cat "$WORK/runtime" "$WORK/image" > "$1"
    chmod 755 "$1"
}

for output in "$@"; do
    output="$(realpath -m "$output")"
    rm -f "$output"
    case "$SYSTEM $output" in
        windows*.zip) (cd "$WORK" && zip -qr "$output" NeoBandit) ;;
        windows*.exe) installer "$output" ;;
        linux*.tar.xz) tar -C "$WORK" --owner=0 --group=0 -cf - NeoBandit | xz -T0 > "$output" ;;
        linux*.AppImage) appimage "$output" ;;
        *) echo "Unknown kind of file: $output" >&2; exit 1 ;;
    esac
    echo "$output: $(du -h "$output" | cut -f1), ${#names[@]} cores"
done
