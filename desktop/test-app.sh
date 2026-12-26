#!/usr/bin/env bash
# Tries the app with small test games, in Git Bash on Windows or on Linux:
#   desktop/test-app.sh APP_FOLDER RESULTS_FOLDER
# Every core must load; each game must draw a picture, write its autosave and start from it the next
# time. RESULTS gets the logs and pictures. NEEDS_VULKAN=1: a computer without Vulkan fails too.
set -uo pipefail

APP="$(realpath "$1")"
RESULTS="$(realpath -m "$2")"
ROMS="$(cd "$(dirname "$0")/.." && pwd)/modules/libretrodroid/src/main/cpp/desktop/headless/testroms"
PYTHON="$(command -v python3 || command -v python)"
EXE="$APP/neobandit"; [[ -f "$APP/NeoBandit.exe" ]] && EXE="$APP/NeoBandit.exe"
mkdir -p "$RESULTS/games"
cd "$RESULTS"
failures=0
fail() { echo "FAIL  $1"; failures=$((failures + 1)); }

# Colours in a picture (32-bit BMP).
colours() {
    "$PYTHON" - "$1" <<'PY'
import struct, sys
data = open(sys.argv[1], "rb").read()
start = struct.unpack_from("<I", data, 10)[0]
print(len({data[i:i + 3] for i in range(start, len(data) - 3, struct.unpack_from("<H", data, 28)[0] // 8)}))
PY
}

echo "== Cores"
"$EXE" --check-cores "$APP/cores" 2>&1 | tee cores.log
grep -q "^ok " cores.log && ! grep -q "^FAILED" cores.log || fail "cores"

echo "== Library"
mkdir -p "library/Mis juegos ñ/PSX" "library/Mis juegos ñ/bios"
"$PYTHON" "$ROMS/make_nes.py" "library/Mis juegos ñ/test.nes"
head -c 300000 /dev/zero > "library/Mis juegos ñ/PSX/Crash Bandicoot - Warped (USA).chd"
head -c 100 /dev/zero > "library/Mis juegos ñ/notes.txt"
for try in new known; do
    timeout 60 "$EXE" --data libdata --list-games "library/Mis juegos ñ" 2>&1 | tr -d '\r' | tee library.log
    found=$(grep -c "^game " library.log)
    [[ $found == 2 ]] && grep -q "^game PSX | Crash" library.log || fail "library ($try): $found games found instead of 2"
done

echo "== Saves of another emulator"
rm -rf other libdata/saves libdata/states
mkdir -p other/saves other/states/fceumm libdata/saves/nes
head -c 8192 /dev/urandom > other/saves/TEST.sav
head -c 5000 /dev/urandom > other/states/fceumm/test.nes.slot1
head -c 100 /dev/urandom > other/states/fceumm/test.stat
head -c 100 /dev/urandom > other/saves/nobodyknows.srm
echo old > libdata/saves/nes/test.srm
"$PYTHON" -c 'import zipfile; z = zipfile.ZipFile("other.zip", "w"); z.write("other/saves/TEST.sav", "a/saves/Test (Europe).srm")'
for source in other other.zip; do
    timeout 60 "$EXE" --data libdata --import-saves $source 2>&1 | tr -d '\r' | tee import.log
    grep -q "^imported 1 saves" import.log || fail "importing $source"
done
cmp -s other/saves/TEST.sav libdata/saves/nes/test.srm && [[ -f libdata/states/nes/test.state1 ]] &&
    [[ "$(cat libdata/saves/nes/test.srm.backup1)" == old ]] || fail "imported saves"

echo "== Games"
"$PYTHON" "$ROMS/make_nes.py" games/test.nes
"$PYTHON" "$ROMS/make_gb.py" games/test.gb
"$PYTHON" "$ROMS/make_ws.py" games/test.ws
# An empty cartridge: the console's own screen, drawn with OpenGL by the core.
head -c 4096 /dev/zero > games/empty.vec
# Zipped, and names with accents and with a sign Windows has no files with.
"$PYTHON" -c 'import zipfile; z = zipfile.ZipFile("games/Pokémon (test).zip", "w", zipfile.ZIP_DEFLATED); z.write("games/test.nes", "folder/tést?.nes")'

for game in test.nes test.gb test.ws empty.vec "Pokémon (test).zip"; do
    for try in 1 2 restart; do
        restart=$([[ $try == restart ]] && echo --restart || true)
        rm -f picture.bmp
        timeout 100 "$EXE" --data dáta --cores "$APP/cores" --frames 400 $restart --screenshot picture.bmp "games/$game" > /dev/null 2>&1
        status=$?
        cp dáta/log.txt "$game-$try.log"
        [[ -f picture.bmp ]] && cp picture.bmp "$game-$try.bmp"
        count=$([[ -f picture.bmp ]] && colours picture.bmp || echo 0)
        if [[ $status != 0 ]]; then fail "$game, run $try: exit code $status"; tail -5 dáta/log.txt
        elif [[ $count -lt 2 ]]; then fail "$game, run $try: no picture"
        elif ! grep -q "Autosave written" dáta/log.txt; then fail "$game, run $try: no autosave"
        elif [[ $try == 2 ]] && ! grep -q "Autosave loaded" dáta/log.txt; then fail "$game: autosave not loaded"
        elif [[ $try == restart ]] && grep -q "Autosave loaded" dáta/log.txt; then fail "$game: the restart loaded the autosave"
        elif [[ $try == restart && -z "$(find dáta/states -name "$(basename "$game" ".${game##*.}").state.auto.bak1")" ]]; then fail "$game: the restart kept no copy of the autosave"
        else echo "ok    $game, run $try ($count colours)"; fi
    done
done

echo "== Vulkan"
mkdir -p vulkan
printf '[video]\ngraphicsApi=2\n' > vulkan/settings.ini
# As it is, and without a driver: OpenGL takes its place. The last game's core only has OpenGL.
for try in "test.nes" "test.nes none" "empty.vec"; do
    read -r game driver <<< "$try"
    rm -f picture.bmp
    # Set but empty, it would hide every driver.
    env ${driver:+VK_DRIVER_FILES=$driver} timeout 100 "$EXE" --data vulkan --cores "$APP/cores" --frames 200 --screenshot picture.bmp "games/$game" > /dev/null 2>&1
    status=$?
    cp vulkan/log.txt "vulkan-${try// /-}.log"
    count=$([[ -f picture.bmp ]] && colours picture.bmp || echo 0)
    how=$(grep -q "Graphics: " vulkan/log.txt && echo OpenGL || echo Vulkan)
    there=$(grep -q "No Vulkan here" vulkan/log.txt && echo no || echo yes)
    if [[ $status != 0 ]]; then fail "$try with Vulkan: exit code $status"; tail -5 vulkan/log.txt
    elif [[ $count -lt 2 ]]; then fail "$try with Vulkan: no picture"
    elif [[ $try == test.nes && $there == no && ${NEEDS_VULKAN:-0} == 1 ]]; then fail "$try: Vulkan doesn't work here"; grep "No Vulkan here" vulkan/log.txt
    elif [[ $try == test.nes && $there == yes && $how != Vulkan ]]; then fail "$try: not drawn with Vulkan"
    elif [[ $try == empty.vec && $how != OpenGL ]]; then fail "$try: not drawn with OpenGL"
    else echo "ok    $try, Vulkan here: $there, drawn with $how ($count colours)"; fi
done

echo "== Touch controls"
# Drawn with both; the picture isn't the same as without them.
for vulkan in false true; do
    mkdir -p touch
    printf '[video]\ngraphicsApi=%s\n' $([[ $vulkan == true ]] && echo 2 || echo 1) > touch/settings.ini
    for how in "" --touch; do
        timeout 100 "$EXE" --data touch --cores "$APP/cores" --restart --frames 200 $how --screenshot "touch$how.bmp" games/test.nes > /dev/null 2>&1 || fail "touch controls, Vulkan $vulkan: exit code $?"
    done
    without=$(colours touch.bmp) with=$(colours touch--touch.bmp)
    drew=$(grep -q "Graphics: " touch/log.txt && echo false || echo true)
    if [[ ${NEEDS_VULKAN:-0} == 1 && $drew != "$vulkan" ]]; then fail "touch controls, Vulkan $vulkan: drawn with the other one"
    elif [[ $with -gt $without ]]; then echo "ok    touch controls, Vulkan $vulkan ($without colours, with them $with)"; else fail "touch controls, Vulkan $vulkan: not drawn"; fi
done

echo "== Full screen UI"
for vulkan in false true; do
    mkdir -p bigscreen
    printf '[video]\ngraphicsApi=%s\n' $([[ $vulkan == true ]] && echo 2 || echo 1) > bigscreen/settings.ini
    rm -f picture.bmp
    timeout 100 "$EXE" --data bigscreen --cores "$APP/cores" --library "library/Mis juegos ñ" --fullscreen-ui --frames 200 --screenshot picture.bmp > /dev/null 2>&1
    status=$?
    cp bigscreen/log.txt "bigscreen-$vulkan.log"
    count=0
    [[ -f picture.bmp ]] && cp picture.bmp "bigscreen-$vulkan.bmp" && count=$(colours picture.bmp)
    if [[ $status != 0 ]]; then fail "full screen UI, Vulkan $vulkan: exit code $status"; tail -5 bigscreen/log.txt
    elif [[ $count -lt 100 ]]; then fail "full screen UI, Vulkan $vulkan: not drawn"
    else echo "ok    full screen UI, Vulkan $vulkan ($count colours)"; fi
done

echo "== A save copied by hand"
# Older than the autosave, but not the save the autosave was made with.
save="dáta/saves/nes/test.srm"
play() { timeout 100 "$EXE" --data dáta --cores "$APP/cores" --frames 400 games/test.nes > /dev/null 2>&1; }
mkdir -p "$(dirname "$save")"
head -c 8192 /dev/urandom > "$save"
play
play; grep -q "Autosave loaded" dáta/log.txt || fail "the same save: autosave not loaded"
touch "$save"; play; grep -q "Autosave loaded" dáta/log.txt || fail "the same save with a new date: autosave not loaded"
head -c 8192 /dev/urandom > "$save"; touch -d 2020-01-01 "$save"
play; grep -q "Autosave loaded" dáta/log.txt && fail "a copied save: the autosave was loaded"
grep -q "starting from the save" dáta/log.txt || fail "a copied save: not used"
grep -h "Graphics:\|Sound:\|Screen:" "test.nes-1.log"
rm -f picture.bmp
[[ $failures == 0 ]] && echo "all checks passed"
exit $((failures > 0))
