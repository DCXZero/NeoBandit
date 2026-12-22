# Lemuroid-S for desktop (Windows, Linux): the engine (LibretroDroid's core/), the shared app logic
# (native/shared) and SDL3 for the window, sound and controllers. Today a plain window that plays a
# game; the Qt app comes next.
#
#   Linux:                 cmake -S desktop -B build-desktop -G Ninja && ninja -C build-desktop
#   Windows, from Linux:   the same with -DCMAKE_TOOLCHAIN_FILE=<repo>/desktop/mingw-toolchain.cmake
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

add_executable(lemuroid WIN32
        src/main.cpp
        src/app.cpp
        src/controls.cpp
        src/datafolder.cpp
        src/gamefile.cpp
        src/overlay.cpp
        src/platform_sdl.cpp
        src/session.cpp
)
target_compile_options(lemuroid PRIVATE -Wall -Wextra)
target_link_libraries(lemuroid PRIVATE libretrodroid_core lemuroid_shared SDL3::SDL3-static ${CMAKE_DL_LIBS})
if(WIN32)
    # One .exe, with no other files needed.
    target_link_options(lemuroid PRIVATE -static)
    target_sources(lemuroid PRIVATE src/windows/lemuroid.rc)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(lemuroid PRIVATE Threads::Threads)
endif()
