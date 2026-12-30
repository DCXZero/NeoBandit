# NeoBandit: the shared C++ app logic (native/shared) for Android, called from Kotlin through JNI.
cmake_minimum_required(VERSION 3.13.2)
project(lemuroidshared CXX)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../../../../native/shared lemuroid_shared)

add_library(lemuroidshared SHARED
        jniutils.cpp
        jni_scanner.cpp
        jni_catalog.cpp
        jni_arcade.cpp
        jni_bios.cpp
        jni_library.cpp
        jni_covers.cpp
        jni_patches.cpp
        jni_saves.cpp
        jni_cheats.cpp
        jni_coreoptions.cpp
        jni_input.cpp
        jni_touch.cpp
        jni_video.cpp
        jni_loading.cpp
)

target_compile_options(lemuroidshared PRIVATE -Wall)
target_link_libraries(lemuroidshared lemuroid_shared log)

# Support 16k pages for Android 15
target_link_options(lemuroidshared PRIVATE "-Wl,-z,max-page-size=16384")
