#!/usr/bin/env bash
# Tries the app with small test games, in Git Bash on Windows or on Linux:
#   desktop/test-app.sh APP_FOLDER RESULTS_FOLDER
# Every core must load; each game must draw a picture, write its autosave and start from it the next
# time. RESULTS gets the logs and pictures. NEEDS_VULKAN=1: a computer without Vulkan fails too.
set -uo pipefail

APP="$(realpath "$1")"
RESULTS="$(realpath -m "$2")"
ROMS="$(cd "$(dirname "$0")/.." && pwd)/android/modules/libretrodroid/src/main/cpp/desktop/headless/testroms"
PYTHON="$(command -v python3 || command -v python)"
EXE="$APP/neobandit"; [[ -f "$APP/NeoBandit.exe" ]] && EXE="$APP/NeoBandit.exe"
mkdir -p "$RESULTS/games"
cd "$RESULTS" || exit 1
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

# The other graphics APIs, by their number in the settings. The Direct3D ones are always there: Windows draws with the
# processor without a graphics card.
apis=("1 OpenGL" "2 Vulkan")
[[ "$EXE" == *.exe ]] && apis+=("3 Direct3D 11" "4 Direct3D 12") && export NEOBANDIT_CHECK_DIRECT3D=1
grep -q "No Vulkan here" "test.nes-1.log" && vulkan=no || vulkan=yes
[[ $vulkan == no && ${NEEDS_VULKAN:-0} == 1 ]] && fail "Vulkan doesn't work here" && grep "No Vulkan here" "test.nes-1.log"
# Runs the app with an API: RUN FOLDER API ARGUMENTS. Leaves picture.bmp.
run() {
    local folder="$1" api="$2"
    shift 2
    mkdir -p "$folder"
    printf '[video]\ngraphicsApi=%s\nfilter=%s\n%s\n' "${api%% *}" "${filter:-hd}" "${more:-}" > "$folder/settings.ini"
    rm -f picture.bmp
    timeout 100 "$EXE" --data "$folder" --cores "$APP/cores" --screenshot picture.bmp "$@" > /dev/null 2>&1
}
# What it was drawn with, by its log.
drawn() { sed -nE 's/.*Graphics: .*(OpenGL|Vulkan|Direct3D 1[12]).*/\1/p' "$1/log.txt" | tail -1; }
# Checks the last run: STATUS NAME FOLDER API COLOURS.
look() {
    local name="$2 with ${4#* }" log="$2-${4#* }" expected="${4#* }" count=0
    cp "$3/log.txt" "$log.log"
    [[ -f picture.bmp ]] && cp picture.bmp "$log.bmp" && count=$(colours picture.bmp)
    [[ $expected == Vulkan && $vulkan == no ]] && expected=OpenGL
    if [[ $1 != 0 ]]; then fail "$name: exit code $1"; tail -5 "$log.log"
    elif [[ $count -lt $5 ]]; then fail "$name: no picture"
    elif [[ "$(drawn "$3")" != "$expected" ]]; then fail "$name: drawn with $(drawn "$3")"
    elif grep "Direct3D check: " "$log.log"; then fail "$name: Direct3D's checks"
    else echo "ok    $name ($count colours)"; fi
}

echo "== Graphics APIs"
for api in "${apis[@]}"; do
    for filter in sharp hd smooth crt; do
        run apis "$api" --restart --frames 200 games/test.nes
        look $? "$filter" apis "$api" 2
        # The same picture as OpenGL's, but for the roundings. Not CRT: at most sizes some of its lines are between two
        # rows, and each API chooses one. The engine's tests compare it at a size where they aren't.
        [[ $api == 1* || $filter == crt ]] || "$PYTHON" "$ROMS/../samepicture.py" "$filter-OpenGL.bmp" "$filter-${api#* }.bmp" || fail "$filter with ${api#* }: another picture"
    done
    filter=hd more="immersive=true" run apis "$api" --restart --frames 200 games/test.nes
    look $? immersive apis "$api" 2
    # Its core draws by itself, with OpenGL, Vulkan or Direct3D 11, which is also what cores get with 12.
    run apis "$api" --frames 200 games/empty.vec
    look $? "empty.vec, wants ${api#* }," apis "$([[ $api == 4* ]] && echo "3 Direct3D 11" || echo "$api")" 2
    # The picture isn't the same as without them.
    run apis "$api" --restart --frames 200 --touch games/test.nes
    look $? "touch controls" apis "$api" $(($(colours "hd-${api#* }.bmp") + 1))
    run bigscreen "$api" --library "library/Mis juegos ñ" --fullscreen-ui --frames 200
    look $? "full screen UI" bigscreen "$api" 100
done
# Without a Vulkan driver another one takes its place. Set but empty, it would hide every driver.
for api in "2 Vulkan" "0 Automatic"; do
    VK_DRIVER_FILES=none run none "$api" --restart --frames 200 games/test.nes
    look $? "without Vulkan, ${api#* }" none "$([[ $api == 0* && "$EXE" == *.exe ]] && echo "3 Direct3D 11" || echo "1 OpenGL")" 2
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
