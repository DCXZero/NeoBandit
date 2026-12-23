# Lemuroid-S for desktop (Windows, Linux): the engine (LibretroDroid's core/), the shared app logic
# (native/shared), Qt 6 for the windows and SDL3 for sound and controllers.
#
#   Qt, once:              desktop/build-qt.sh QT_FOLDER
#   Linux:                 cmake -S desktop -B build-desktop -G Ninja -DQt6_DIR=QT_FOLDER/linux/lib/cmake/Qt6
#                          ninja -C build-desktop
#   Windows, from Linux:   the same with -DQt6_DIR=QT_FOLDER/windows/lib/cmake/Qt6 -DQT_HOST_PATH=QT_FOLDER/linux
#                          -DCMAKE_TOOLCHAIN_FILE=<repo>/desktop/mingw-toolchain.cmake
#                          (Ubuntu: g++-mingw-w64-x86-64-posix and libz-mingw-w64-dev)
cmake_minimum_required(VERSION 3.24)
project(lemuroid_app C CXX)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(REPO ${CMAKE_CURRENT_SOURCE_DIR}/..)

include(FetchContent)
# Only sound and controllers.
set(SDL_VIDEO OFF CACHE BOOL "" FORCE)
set(SDL_RENDER OFF CACHE BOOL "" FORCE)
set(SDL_GPU OFF CACHE BOOL "" FORCE)
set(SDL_CAMERA OFF CACHE BOOL "" FORCE)
set(SDL_UNIX_CONSOLE_BUILD ON CACHE BOOL "" FORCE)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3
        URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
        URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
        SYSTEM
)
FetchContent_MakeAvailable(SDL3)

set(LEMUROID_DESKTOP_GL ON CACHE BOOL "" FORCE)
include_directories(SYSTEM third_party/khronos)
add_subdirectory(${REPO}/modules/libretrodroid/src/main/cpp/core core)
add_subdirectory(${REPO}/native/shared shared)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Sql)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

qt_add_executable(lemuroid WIN32
        resources/resources.qrc
        src/main.cpp
        src/aboutdialog.cpp
        src/bindings.cpp
        src/cheatsdialog.cpp
        src/cheatstore.cpp
        src/controls.cpp
        src/controlspage.cpp
        src/gamepadpicture.cpp
        src/covers.cpp
        src/coversimport.cpp
        src/datafolder.cpp
        src/detailspanel.cpp
        src/gamefile.cpp
        src/gamelist.cpp
        src/gamemenu.cpp
        src/gameview.cpp
        src/keyboards.cpp
        src/keys.cpp
        src/library.cpp
        src/linuxgpu.cpp
        src/mainwindow.cpp
        src/overlay.cpp
        src/platform_sdl.cpp
        src/player.cpp
        src/playerspage.cpp
        src/remapfile.cpp
        src/savesimport.cpp
        src/session.cpp
        src/settingsdialog.cpp
        src/statesdialog.cpp
        src/card.cpp
        src/messages.cpp
        src/microphone.cpp
        src/veil.cpp
        src/systemstats.cpp
        src/texts.cpp
        src/theme.cpp
        src/updates.cpp
)
target_compile_options(lemuroid PRIVATE -Wall -Wextra)
target_link_libraries(lemuroid PRIVATE libretrodroid_core lemuroid_shared SDL3::SDL3-static
        Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Sql ${CMAKE_DL_LIBS})
if(WIN32)
    # One .exe, with no other files needed.
    target_link_options(lemuroid PRIVATE -static)
    target_link_libraries(lemuroid PRIVATE pdh hid)
    target_sources(lemuroid PRIVATE src/windows/lemuroid.rc)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(lemuroid PRIVATE Threads::Threads)
endif()

# The game database and the names of the covers, next to the app as in the zip.
add_custom_command(TARGET lemuroid POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:lemuroid>/data
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${REPO}/modules/lemuroid-metadata-libretro-db/src/main/assets/libretro-db.sqlite
                ${REPO}/modules/lemuroid-metadata-libretro-db/src/main/assets/covers.txt
                $<TARGET_FILE_DIR:lemuroid>/data)

# cmake -DLEMUROID_APP_TESTS=ON, then run lemuroid_app_tests.
option(LEMUROID_APP_TESTS "Build the controls' tests" OFF)
if(LEMUROID_APP_TESTS)
    add_executable(lemuroid_app_tests tests/controls_test.cpp tests/linuxgpu_test.cpp tests/coversimport_test.cpp tests/microphone_test.cpp
            src/bindings.cpp src/controls.cpp src/coversimport.cpp src/linuxgpu.cpp src/microphone.cpp)
    target_include_directories(lemuroid_app_tests PRIVATE src ${REPO}/native/shared/third_party)
    target_link_libraries(lemuroid_app_tests PRIVATE libretrodroid_core lemuroid_shared SDL3::SDL3-static Qt6::Core)
endif()
