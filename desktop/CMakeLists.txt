# NeoBandit for desktop (Windows, Linux): the engine (LibretroDroid's core/), the shared app logic
# (native/shared), Qt 6 for the windows and SDL3 for sound and controllers.
#
#   Qt, once:              desktop/build-qt.sh QT_FOLDER
#   Linux:                 cmake -S desktop -B build-desktop -G Ninja -DQt6_DIR=QT_FOLDER/linux/lib/cmake/Qt6
#                          ninja -C build-desktop
#   Windows, from Linux:   the same with -DQt6_DIR=QT_FOLDER/windows/lib/cmake/Qt6 -DQT_HOST_PATH=QT_FOLDER/linux
#                          -DCMAKE_TOOLCHAIN_FILE=<repo>/desktop/mingw-toolchain.cmake
#                          (Ubuntu: g++-mingw-w64-x86-64-posix and libz-mingw-w64-dev)
cmake_minimum_required(VERSION 3.24)
project(neobandit C CXX)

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
# Only its shapes and letters, for the full-screen UI. It has no CMakeLists.txt.
FetchContent_Declare(imgui
        URL https://github.com/ocornut/imgui/archive/refs/tags/v1.92.9.tar.gz
        URL_HASH SHA256=af97ed649182c39314320514a672b82008ab462b9293fe23d37b30bfa5d05519
)
FetchContent_MakeAvailable(SDL3 imgui)

add_library(imgui STATIC ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp ${imgui_SOURCE_DIR}/imgui_tables.cpp ${imgui_SOURCE_DIR}/imgui_widgets.cpp)
target_include_directories(imgui SYSTEM PUBLIC ${imgui_SOURCE_DIR})
target_compile_definitions(imgui PUBLIC IMGUI_DISABLE_DEMO_WINDOWS IMGUI_DISABLE_DEBUG_TOOLS IMGUI_DISABLE_DEFAULT_FONT IMGUI_DISABLE_OBSOLETE_FUNCTIONS
        IMGUI_DISABLE_WIN32_FUNCTIONS IMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS IMGUI_USE_WCHAR32)

set(LEMUROID_DESKTOP_GL ON CACHE BOOL "" FORCE)
set(LEMUROID_VULKAN ON CACHE BOOL "" FORCE)
include_directories(SYSTEM third_party/khronos third_party/vulkan)
add_subdirectory(${REPO}/android/modules/libretrodroid/src/main/cpp/core core)
add_subdirectory(${REPO}/native/shared shared)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Sql)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

option(NEOBANDIT_TEST_ICON "The red icon of test builds" OFF)
set(APP_ICON app)
if(NEOBANDIT_TEST_ICON)
    set(APP_ICON app-test)
endif()

qt_add_executable(neobandit WIN32
        resources/${APP_ICON}.qrc
        resources/resources.qrc
        src/main.cpp
        src/aboutdialog.cpp
        src/bigcheats.cpp
        src/bigpages.cpp
        src/bigsettings.cpp
        src/bigscreen/canvas.cpp
        src/bigscreen/letters.cpp
        src/bigscreen/ui.cpp
        src/bigscreen/uidraw.cpp
        src/bindings.cpp
        src/cheatstore.cpp
        src/controllertypes.cpp
        src/controls.cpp
        src/controlspage.cpp
        src/gamepadpicture.cpp
        src/covers.cpp
        src/coversimport.cpp
        src/datafolder.cpp
        src/detailspanel.cpp
        src/drive.cpp
        src/droplabel.cpp
        src/gamefile.cpp
        src/gamelist.cpp
        src/gameview.cpp
        src/keyboards.cpp
        src/keys.cpp
        src/library.cpp
        src/linuxgpu.cpp
        src/mainwindow.cpp
        src/overlay.cpp
        src/platform_sdl.cpp
        src/framequeue.cpp
        src/player.cpp
        src/playerspage.cpp
        src/remapfile.cpp
        src/savesimport.cpp
        src/session.cpp
        src/settingdata.cpp
        src/settingsdialog.cpp
        src/setup.cpp
        src/bigsetup.cpp
        src/card.cpp
        src/menubuttons.cpp
        src/messages.cpp
        src/microphone.cpp
        src/veil.cpp
        src/loadingbar.cpp
        src/driverstarts.cpp
        src/graphicsapi.cpp
        src/windowgraphics.cpp
        src/systemstats.cpp
        src/texts.cpp
        src/translate.cpp
        src/touchcontrols.cpp
        src/touchdialog.cpp
        src/theme.cpp
        src/updates.cpp
        src/versionreport.cpp
)
target_compile_options(neobandit PRIVATE -Wall -Wextra)
# The cores that go with this version: the same ones in every release.
file(STRINGS ${REPO}/android/modules/retrograde-app-shared/src/main/java/com/swordfish/lemuroid/lib/core/CoresRelease.kt CORES_VERSION REGEX "const val VERSION = ")
string(REGEX REPLACE ".*\"(.*)\".*" "\\1" CORES_VERSION "${CORES_VERSION}")
set_source_files_properties(src/versionreport.cpp PROPERTIES COMPILE_DEFINITIONS CORES_VERSION="${CORES_VERSION}")
# Cloud saves: a "Desktop app" client from Google Cloud, of the project that Android's is in. Without it the app doesn't offer them.
set(NEOBANDIT_GOOGLE_CLIENT_ID "" CACHE STRING "Google's client id")
set(NEOBANDIT_GOOGLE_CLIENT_SECRET "" CACHE STRING "Google's client secret, which isn't really one in a program people have")
if(NEOBANDIT_GOOGLE_CLIENT_ID)
    target_compile_definitions(neobandit PRIVATE NEOBANDIT_GOOGLE_CLIENT_ID="${NEOBANDIT_GOOGLE_CLIENT_ID}"
            NEOBANDIT_GOOGLE_CLIENT_SECRET="${NEOBANDIT_GOOGLE_CLIENT_SECRET}")
endif()
target_include_directories(neobandit PRIVATE src)
target_link_libraries(neobandit PRIVATE libretrodroid_core lemuroid_shared imgui SDL3::SDL3-static
        Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Sql ${CMAKE_DL_LIBS})
if(WIN32)
    # One .exe, with no other files needed.
    target_link_options(neobandit PRIVATE -static)
    target_link_libraries(neobandit PRIVATE pdh hid)
    target_sources(neobandit PRIVATE src/windows/neobandit.rc)
    if(NEOBANDIT_TEST_ICON)
        set_source_files_properties(src/windows/neobandit.rc PROPERTIES COMPILE_DEFINITIONS TEST_ICON)
    endif()
else()
    find_package(Threads REQUIRED)
    target_link_libraries(neobandit PRIVATE Threads::Threads)
    # The libraries that come with the app, also for each other.
    set_target_properties(neobandit PROPERTIES BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "$ORIGIN/lib")
    target_link_options(neobandit PRIVATE -Wl,--disable-new-dtags)
endif()

# The game database and the names of the covers, next to the app as in the zip.
add_custom_command(TARGET neobandit POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:neobandit>/data
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${REPO}/android/modules/lemuroid-metadata-libretro-db/src/main/assets/libretro-db.sqlite
                ${REPO}/android/modules/lemuroid-metadata-libretro-db/src/main/assets/covers.txt
                $<TARGET_FILE_DIR:neobandit>/data
        COMMAND ${CMAKE_COMMAND} -E copy_if_different THIRD-PARTY-LICENSES.txt $<TARGET_FILE_DIR:neobandit>
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

# cmake -DNEOBANDIT_TESTS=ON, then run neobandit_tests.
option(NEOBANDIT_TESTS "Build the controls' tests" OFF)
if(NEOBANDIT_TESTS)
    add_executable(neobandit_tests tests/controls_test.cpp tests/controllertypes_test.cpp tests/linuxgpu_test.cpp tests/coversimport_test.cpp tests/drive_test.cpp tests/letters_test.cpp tests/microphone_test.cpp tests/driverstarts_test.cpp tests/gamefile_test.cpp
            src/bigscreen/letters.cpp src/bindings.cpp src/controllertypes.cpp src/controls.cpp src/coversimport.cpp src/datafolder.cpp src/drive.cpp src/linuxgpu.cpp
            src/microphone.cpp src/texts.cpp src/translate.cpp src/driverstarts.cpp src/gamefile.cpp)
    target_include_directories(neobandit_tests PRIVATE src ${REPO}/native/shared/third_party)
    target_link_libraries(neobandit_tests PRIVATE libretrodroid_core lemuroid_shared SDL3::SDL3-static Qt6::Core Qt6::Network)
endif()
