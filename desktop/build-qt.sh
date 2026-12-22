#!/usr/bin/env bash
# Builds the parts of Qt 6 the app uses, as static libraries: for Linux, then for Windows (which
# needs the Linux one's tools). The app stays a single file.
#
#   desktop/build-qt.sh FOLDER [linux|windows|windows-only|all] [QTBASE_SOURCE]
#
# windows-only: just the tools for Linux (no app can be built with them), then Windows.
# Results: FOLDER/linux and FOLDER/windows, for CMake's Qt6_DIR (FOLDER/<os>/lib/cmake/Qt6) and
# QT_HOST_PATH (FOLDER/linux).
set -euo pipefail

VERSION=6.11.3
here=$(cd "$(dirname "$0")" && pwd)
out=$(mkdir -p "$1" && cd "$1" && pwd)
what=${2:-all}
source=${3:-$out/src}

if [ ! -f "$source/CMakeLists.txt" ]; then
    git clone -q --depth 1 -c advice.detachedHead=false -b "v$VERSION" https://github.com/qt/qtbase "$source"
fi

common=(
    -G Ninja -DCMAKE_BUILD_TYPE=MinSizeRel -DBUILD_SHARED_LIBS=OFF
    -DQT_BUILD_TESTS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_GENERATE_SBOM=OFF
    -DFEATURE_dbus=OFF -DFEATURE_printsupport=OFF -DFEATURE_testlib=OFF -DFEATURE_vulkan=OFF
    -DFEATURE_sql_odbc=OFF -DFEATURE_sql_psql=OFF -DFEATURE_sql_mysql=OFF -DFEATURE_system_sqlite=OFF
    -DFEATURE_zstd=OFF -DFEATURE_glib=OFF -DFEATURE_icu=OFF -DFEATURE_androiddeployqt=OFF
    -DFEATURE_system_pcre2=OFF -DFEATURE_system_doubleconversion=OFF -DFEATURE_system_libb2=OFF
    -DFEATURE_system_png=OFF -DFEATURE_system_jpeg=OFF -DFEATURE_system_zlib=OFF -DINPUT_opengl=desktop
)

build() {
    local os=$1; shift
    cmake -S "$source" -B "$out/build-$os" -DCMAKE_INSTALL_PREFIX="$out/$os" "${common[@]}" "$@" > "$out/configure-$os.log" 2>&1 ||
        { tail -40 "$out/configure-$os.log"; exit 1; }
    ninja -C "$out/build-$os" install > "$out/build-$os.log" 2>&1 || { grep -A15 "FAILED\|error" "$out/build-$os.log" | head -60; exit 1; }
    rm -rf "$out/build-$os"
}

case $what in
    linux | all) build linux -DFEATURE_wayland=OFF ;;
    windows-only) build linux -DFEATURE_wayland=OFF -DFEATURE_xcb=OFF -DFEATURE_sql=OFF -DFEATURE_network=OFF -DINPUT_opengl=no ;;
esac
if [ "$what" != linux ]; then
    build windows -DCMAKE_TOOLCHAIN_FILE="$here/mingw-toolchain.cmake" -DQT_HOST_PATH="$out/linux" -DFEATURE_schannel=ON -DFEATURE_openssl=OFF
fi
