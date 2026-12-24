#!/usr/bin/env bash
# Makes the download: the app, every core, the game database and the readme.
#   desktop/package.sh NEOBANDIT.EXE OUTPUT.zip [CORES_FOLDER]       Windows
#   desktop/package.sh NEOBANDIT OUTPUT.tar.xz [CORES_FOLDER]        Linux
# Cores come from libretro's build server (kept in CORES_FOLDER, if given, for the next time).
set -euo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
EXE="$(realpath "$1")"
OUTPUT="$(realpath -m "$2")"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
CORES="$(realpath -m "${3:-$WORK/cores}")"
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
rm -f "$OUTPUT"
if [[ $SYSTEM == windows ]]; then
    cp "$EXE" "$APP/NeoBandit.exe"
    for text in README THIRD-PARTY-LICENSES; do sed 's/$/\r/' "$REPO/desktop/$text.txt" > "$APP/$text.txt"; done
    (cd "$WORK" && zip -qr "$OUTPUT" NeoBandit)
else
    install -m 755 "$EXE" "$APP/neobandit"
    cp "$REPO/desktop/"{README,THIRD-PARTY-LICENSES}.txt "$APP/"
    # What Qt needs and many systems don't come with.
    mkdir "$APP/lib"
    ldd "$EXE" | awk '$1 ~ /^libxcb-(cursor|icccm|image|keysyms|render-util|shape|util|xkb)\.|^libxkbcommon-x11\./ {print $3}' | xargs -I{} cp -L {} "$APP/lib/"
    [[ -f "$APP/lib/libxcb-cursor.so.0" ]] || { echo "Missing libraries" >&2; exit 1; }
    tar -C "$WORK" --owner=0 --group=0 -cf - NeoBandit | xz -T0 > "$OUTPUT"
fi
echo "$OUTPUT: $(du -h "$OUTPUT" | cut -f1), ${#names[@]} cores"
