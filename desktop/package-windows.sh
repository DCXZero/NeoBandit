#!/usr/bin/env bash
# Makes the Windows zip: the app, every core, the game database and the readme.
#   desktop/package-windows.sh LEMUROID.EXE OUTPUT.zip [CORES_FOLDER]
# Cores come from libretro's build server (kept in CORES_FOLDER, if given, for the next time).
set -euo pipefail

REPO="$(cd "$(dirname "$0")/.." && pwd)"
EXE="$(realpath "$1")"
OUTPUT="$(realpath -m "$2")"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
CORES="$(realpath -m "${3:-$WORK/cores}")"
SERVER="https://buildbot.libretro.com/nightly/windows/x86_64/latest"

# The catalog's cores: lines such as {"STELLA", "stella", "Stella", "lib..."}. Desktops have one mupen64plus_next.
mapfile -t names < <(sed -nE 's/^ *\{"[A-Z0-9_]+", "([a-z0-9_]+)", .*_libretro_android\.so"\},$/\1/p' \
    "$REPO/native/shared/src/catalog/systems.cpp" | sed 's/_gles3$//')
[[ ${#names[@]} -ge 28 ]] || { echo "Only ${#names[@]} cores found in the catalog" >&2; exit 1; }

mkdir -p "$CORES" "$WORK/zips"
download() {
    [[ -f "$2/$1_libretro.dll" ]] && return
    curl -sfL --retry 4 -o "$3/$1.zip" "$4/$1_libretro.dll.zip" && unzip -oq "$3/$1.zip" -d "$2"
}
export -f download
printf '%s\n' "${names[@]}" | xargs -P 8 -I{} bash -c 'download "$@"' _ {} "$CORES" "$WORK/zips" "$SERVER" || true
for name in "${names[@]}"; do
    [[ -f "$CORES/${name}_libretro.dll" ]] || { echo "Missing core: $name" >&2; exit 1; }
done

APP="$WORK/Lemuroid-S"
mkdir -p "$APP/cores" "$APP/bios" "$APP/data"
cp "$EXE" "$APP/lemuroid.exe"
for name in "${names[@]}"; do cp "$CORES/${name}_libretro.dll" "$APP/cores/"; done
cp "$REPO/modules/lemuroid-metadata-libretro-db/src/main/assets/"{libretro-db.sqlite,covers.txt} "$APP/data/"
cp "$REPO/COPYING" "$APP/COPYING.txt"
sed 's/$/\r/' "$REPO/desktop/README.txt" > "$APP/README.txt"
rm -f "$OUTPUT"
(cd "$WORK" && zip -qr "$OUTPUT" Lemuroid-S)
echo "$OUTPUT: $(du -h "$OUTPUT" | cut -f1), ${#names[@]} cores"
