# NeoBandit: the portable LibretroDroid engine. No system headers (JNI, EGL, Oboe, Android): each
# platform links this library and implements platform.h (see ../android for Android).
cmake_minimum_required(VERSION 3.13.2)

add_library(libretrodroid_core STATIC
        libretrodroid.cpp
        core.cpp
        video.cpp
        immersivemode.cpp
        videolayout.cpp
        graphics/graphics.cpp
        graphics/opengl/glgraphics.cpp
        audio.cpp
        timestretch.cpp
        resamplers/linearresampler.cpp
        fpssync.cpp
        environment.cpp
        input.cpp
        shadermanager.cpp
        rumble.cpp
        rumblestate.cpp
        utils/utils.cpp
        utils/libretrodroidexception.cpp
        utils/rect.cpp
)

set_target_properties(libretrodroid_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_features(libretrodroid_core PUBLIC cxx_std_17)
target_compile_options(libretrodroid_core PRIVATE -Wall)
target_include_directories(libretrodroid_core PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/../libretro/libretro-common/include
)

# Desktop OpenGL instead of OpenGL ES (see desktopgl.h). The app gives the headers' folder.
option(LEMUROID_DESKTOP_GL "Draw with desktop OpenGL" OFF)
if(LEMUROID_DESKTOP_GL)
    target_sources(libretrodroid_core PRIVATE desktopgl.cpp)
    target_compile_definitions(libretrodroid_core PUBLIC LEMUROID_DESKTOP_GL=1)
endif()

# Vulkan too, chosen by the app (see LibretroDroid::useVulkan). It gives the headers' folder here also.
option(LEMUROID_VULKAN "Can draw with Vulkan" OFF)
if(LEMUROID_VULKAN)
    target_sources(libretrodroid_core PRIVATE graphics/vulkan/coreshield.cpp graphics/vulkan/vulkandevice.cpp graphics/vulkan/vulkangraphics.cpp)
    target_compile_definitions(libretrodroid_core PUBLIC LEMUROID_VULKAN=1)
endif()

# Direct3D 11 and 12 too, on Windows (see LibretroDroid::useDirect3D).
if(WIN32)
    target_sources(libretrodroid_core PRIVATE graphics/direct3d/direct3d11graphics.cpp graphics/direct3d/direct3d12graphics.cpp graphics/direct3d/windowpictures.cpp)
    target_compile_definitions(libretrodroid_core PUBLIC LEMUROID_DIRECT3D=1)
    target_link_libraries(libretrodroid_core PUBLIC dxguid uuid)
endif()
