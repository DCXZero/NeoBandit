#!/usr/bin/env bash
# Installs, updates and removes the app without asking anything, in Git Bash on Windows:
#   desktop/test-installer.sh NEOBANDIT-SETUP.EXE APP_FOLDER
# APP_FOLDER: the extracted zip, which has to be the same.
set -uo pipefail

SETUP="$(realpath "$1")"
APP="$(realpath "$2")"
LOCAL="$(cygpath "$LOCALAPPDATA")"
PLACE="$LOCAL/Programs/NeoBandit"
SHORTCUT="$(cygpath "$APPDATA")/Microsoft/Windows/Start Menu/Programs/NeoBandit.lnk"
KEY='HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\NeoBandit_is1'
failures=0
check() {
    local what="$1"
    shift
    if "$@"; then echo "ok    $what"; else echo "FAIL  $what"; failures=$((failures + 1)); fi
}
absent() { [[ ! -e "$1" ]]; }
registered() { MSYS_NO_PATHCONV=1 reg query "$KEY" > /dev/null 2>&1; }
unregistered() { ! registered; }
refused() { ! "$@"; }
# Shows what's different.
same() {
    local different
    different="$(diff -rq "$APP" "$1" 2>&1 | grep -v "unins000\|mine.txt")"
    [[ -z "$different" ]] || { echo "$different"; return 1; }
}
# Git Bash would take the options for folders.
quietly() { MSYS_NO_PATHCONV=1 "$@" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART; }
# It goes on from a copy of itself after it ends.
uninstall() {
    quietly "$PLACE/unins000.exe"
    for _ in {1..60}; do unregistered && absent "$PLACE/unins000.exe" && break; sleep 1; done
}

check "installs" quietly "$SETUP"
check "the same files as the zip" same "$PLACE"
check "in the Start menu" test -f "$SHORTCUT"
check "in Windows' list of apps" registered

# An update: files of older versions go away, the user's stay.
echo old > "$PLACE/cores/old_libretro.dll"
echo mine > "$PLACE/mine.txt"
mkdir -p "$LOCAL/NeoBandit/covers" "$LOCAL/NeoBandit/saves"
echo cover > "$LOCAL/NeoBandit/covers/a.png"
echo save > "$LOCAL/NeoBandit/saves/a.srm"
check "updates" quietly "$SETUP"
check "the same files after the update" same "$PLACE"
check "the update keeps other files" test -f "$PLACE/mine.txt"
check "the update keeps the covers" test -f "$LOCAL/NeoBandit/covers/a.png"
check "still in the Start menu" test -f "$SHORTCUT"

"$PLACE/NeoBandit.exe" --data "$(cygpath -w "$PWD/running")" &
sleep 5
check "doesn't update while the app is open" refused quietly "$SETUP"
check "doesn't uninstall while the app is open" refused quietly "$PLACE/unins000.exe"
check "nothing removed while it was open" same "$PLACE"
taskkill //F //IM NeoBandit.exe > /dev/null
wait
sleep 2

uninstall
check "removed from Windows' list of apps" unregistered
check "removed from the Start menu" absent "$SHORTCUT"
check "removed the app" absent "$PLACE/NeoBandit.exe"
check "removed the cores" absent "$PLACE/cores"
check "removed the covers" absent "$LOCAL/NeoBandit/covers"
check "kept other files" test -f "$PLACE/mine.txt"
check "kept the saves" test -f "$LOCAL/NeoBandit/saves/a.srm"
rm -r "$PLACE" "$LOCAL/NeoBandit" running

check "installs in another folder" quietly "$SETUP" "/DIR=$(cygpath -w "$LOCAL")\\Other place\\NeoBandit"
PLACE="$LOCAL/Other place/NeoBandit"
check "the same files there" same "$PLACE"
uninstall
check "removed the folder" absent "$PLACE"

# The test machine's user is an administrator.
PLACE="$(cygpath "$PROGRAMFILES")/NeoBandit"
SHORTCUT="$(cygpath "$ALLUSERSPROFILE")/Microsoft/Windows/Start Menu/Programs/NeoBandit.lnk"
KEY="${KEY/HKCU/HKLM}"
check "installs for everyone" quietly "$SETUP" /ALLUSERS
check "the same files in Program Files" same "$PLACE"
check "in everyone's Start menu" test -f "$SHORTCUT"
check "in everyone's list of apps" registered
check "updates it for everyone, without being told" quietly "$SETUP"
check "not in the user's folder" absent "$LOCAL/Programs/NeoBandit"
uninstall
check "removed it for everyone" absent "$PLACE"
check "removed from everyone's Start menu" absent "$SHORTCUT"

[[ $failures == 0 ]] && echo "all checks passed"
exit $((failures > 0))
