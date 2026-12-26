cmake_minimum_required(VERSION 3.13.2)

# NeoBandit: LibretroDroid for Android = the portable engine (core/) + the Android layer
# (android/: JNI, Oboe audio, microphone, folder access, game files).
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++17 -Wall")

set(LEMUROID_VULKAN ON CACHE BOOL "" FORCE)
add_subdirectory(core)

# Let's include oboe
set (OBOE_DIR oboe)
add_subdirectory (${OBOE_DIR} oboe)

set (LIBRETRO_COMMON
        libretro/libretro-common/vfs/vfs_implementation.c
        libretro/libretro-common/string/stdstring.c
        libretro/libretro-common/encodings/encoding_utf.c
        libretro/libretro-common/file/file_path.c
        libretro/libretro-common/time/rtime.c
)

add_library(libretrodroid SHARED
        android/libretrodroidjni.cpp
        android/platform_android.cpp
        android/vulkanscreen.cpp
        android/oboeaudiooutput.cpp
        android/keycodes.cpp
        android/gamefiles.cpp
        android/utils/javautils.cpp
        android/utils/zipreader.cpp
        android/utils/jnistring.cpp
        android/vfs/vfs.cpp
        android/vfs/saf/vfs_implementation_saf.c
        android/vfs/vfsfile.cpp
        android/vfs/fdwrapper.cpp
        android/microphone/microphone.cpp
        android/microphone/microphoneinterface.cpp
        ${LIBRETRO_COMMON}
)

target_compile_definitions(libretrodroid PRIVATE VFS_FRONTEND HAVE_STRL HAVE_SAF)
target_include_directories(libretrodroid PRIVATE
        ${OBOE_DIR}/include
        ${OBOE_DIR}/src
)

# Support 16k pages for Android 15
target_link_options(libretrodroid PRIVATE "-Wl,-z,max-page-size=16384")

# add lib dependencies
target_link_libraries(libretrodroid
                      libretrodroid_core
                      android
                      log
                      EGL
                      oboe
                      GLESv3
                      z
)
