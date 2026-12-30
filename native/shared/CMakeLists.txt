# NeoBandit shared app logic: everything that isn't UI or hardware, written once in C++ and used
# by every platform (Android through JNI, desktop and consoles directly).
cmake_minimum_required(VERSION 3.13.2)
project(lemuroid_shared CXX)

add_library(lemuroid_shared STATIC
        src/scanner/serialscanner.cpp
        src/catalog/catalog.cpp
        src/catalog/systems.cpp
        src/util/json.cpp
        src/util/files.cpp
        src/util/zip.cpp
        src/bios/bios.cpp
        src/bios/biosdata.cpp
        src/library/metadata.cpp
        src/library/filegroups.cpp
        src/library/covers.cpp
        src/library/patches.cpp
        src/library/arcade.cpp
        src/library/arcadedata.cpp
        src/util/jsonreader.cpp
        src/util/numbers.cpp
        src/saves/saves.cpp
        src/saves/statefiles.cpp
        src/saves/coresaves.cpp
        src/saves/importnames.cpp
        src/cheats/cheats.cpp
        src/coreoptions/coreoptions.cpp
        src/input/controllers.cpp
        src/input/remaps.cpp
        src/input/turbo.cpp
        src/input/keypad.cpp
        src/touch/touchsettings.cpp
        src/touch/tilt.cpp
        src/touch/layout.cpp
        src/touch/engine.cpp
        src/touch/skin.cpp
        src/video/shaders.cpp
        src/stats/sensors.cpp
        src/loading/loading.cpp
)

set_target_properties(lemuroid_shared PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_features(lemuroid_shared PUBLIC cxx_std_20)
target_compile_options(lemuroid_shared PRIVATE -Wall -Wextra)
target_include_directories(lemuroid_shared PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

# zlib: save states (RetroArch's rzip). Android has it in the system; desktops have it too.
find_package(ZLIB REQUIRED)
target_link_libraries(lemuroid_shared PUBLIC ZLIB::ZLIB)

# Unit tests (desktop only): cmake -DLEMUROID_SHARED_TESTS=ON, then run lemuroid_shared_tests.
option(LEMUROID_SHARED_TESTS "Build the unit tests" OFF)
if (LEMUROID_SHARED_TESTS)
    add_executable(lemuroid_shared_tests
            tests/main.cpp
            tests/numbers_test.cpp
            tests/video_stats_test.cpp
            tests/regex_parity_test.cpp
            tests/serialscanner_test.cpp
            tests/catalog_test.cpp
            tests/bios_test.cpp
            tests/arcade_test.cpp
            tests/metadata_test.cpp
            tests/zip_test.cpp
            tests/filegroups_test.cpp
            tests/covers_test.cpp
            tests/patches_test.cpp
            tests/saves_test.cpp
            tests/importnames_test.cpp
            tests/cheats_test.cpp
            tests/coreoptions_test.cpp
            tests/input_test.cpp
            tests/touch_test.cpp
            tests/touch_controls_test.cpp
            tests/loading_test.cpp
    )
    target_include_directories(lemuroid_shared_tests PRIVATE third_party)
    target_link_libraries(lemuroid_shared_tests lemuroid_shared)
endif ()
