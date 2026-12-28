# NeoBandit: LibretroDroid on Linux or Windows = the portable engine (../core) + a platform layer.
# It builds the headless runner (lemuroid-headless), which runs real libretro cores offscreen
# through OpenGL ES (Mesa EGL) and checks pictures, sound, input, states and save memory. On Windows
# (built with desktop/mingw-toolchain.cmake) it only has Vulkan and Direct3D.
#
#   cmake -S android/modules/libretrodroid/src/main/cpp/desktop -B build-desktop -G Ninja
#   ninja -C build-desktop && build-desktop/lemuroid-headless --help
cmake_minimum_required(VERSION 3.13.2)
project(lemuroid_desktop CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(WIN32)
    set(LEMUROID_DESKTOP_GL ON)
    # As desktop/: the names of files are UTF-8.
    set(CMAKE_CXX_STANDARD 20)
endif()
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# -DLEMUROID_DESKTOP_GL=ON: desktop OpenGL, as on Windows, instead of OpenGL ES.
if(LEMUROID_DESKTOP_GL)
    include_directories(SYSTEM ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../../../desktop/third_party/khronos)
endif()
include_directories(SYSTEM ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../../../desktop/third_party/vulkan)
set(LEMUROID_VULKAN ON CACHE BOOL "Can draw with Vulkan")
add_subdirectory(../core core)

if(WIN32)
    set(LIBRARIES -static d3d12 dxgi)
else()
    find_library(EGL_LIBRARY EGL REQUIRED)
    find_library(GLES_LIBRARY GLESv2 REQUIRED)
    set(LIBRARIES ${EGL_LIBRARY} ${GLES_LIBRARY} ${CMAKE_DL_LIBS} pthread)
endif()

add_executable(lemuroid-headless
        headless/main.cpp
        platform_headless.cpp
)
target_include_directories(lemuroid-headless PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(lemuroid-headless PRIVATE -Wall -Wextra)
# A core that does unusual things, for the runner (see run-tests.sh).
add_library(lemuroid-test-core MODULE headless/testcore.cpp headless/testcorevulkan.cpp)
target_include_directories(lemuroid-test-core PRIVATE ../libretro/libretro-common/include)
target_compile_options(lemuroid-test-core PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
set_target_properties(lemuroid-test-core PROPERTIES PREFIX "")
if(WIN32)
    target_sources(lemuroid-test-core PRIVATE headless/testcoredirect3d.cpp)
    target_link_libraries(lemuroid-test-core -static uuid dxguid)
endif()

# The input logic alone, without a core.
add_executable(input-test headless/inputtest.cpp)
target_compile_options(input-test PRIVATE -Wall -Wextra)
target_link_libraries(input-test libretrodroid_core ${LIBRARIES})

# The shaders' sources, to compile them for Vulkan (see core/graphics/vulkan/makeshaders.py).
add_executable(print-shaders ../core/graphics/vulkan/printshaders.cpp platform_headless.cpp)
target_link_libraries(print-shaders libretrodroid_core ${LIBRARIES})

# Fast-forward's sound.
add_executable(stretch-test headless/stretchtest.cpp)
target_compile_options(stretch-test PRIVATE -Wall -Wextra)
target_link_libraries(stretch-test libretrodroid_core ${LIBRARIES})

target_link_libraries(lemuroid-headless
        libretrodroid_core
        ${LIBRARIES}
)
