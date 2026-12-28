// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "cheats/cheats.h"
#include "stats/sensors.h"
#include "video/shaders.h"

#include <filesystem>
#include <fstream>

using namespace lemuroid;

TEST_CASE("Shader choice") {
    using video::Shader;
    using video::HdQuality;
    CHECK(video::autoFilter("NES") == Shader::CRT);
    CHECK(video::autoFilter("GBA") == Shader::LCD);
    CHECK(video::autoFilter("NDS") == Shader::LCD);
    CHECK(video::autoFilter("DREAMCAST") == Shader::Sharp);
    CHECK(video::autoFilter("PSP") == Shader::Sharp);
    CHECK(video::autoFilter("DOS") == Shader::Sharp);
    CHECK(video::autoFilter("NINTENDO_3DS") == Shader::Sharp);
    CHECK(video::autoFilter("VECTREX") == Shader::Default);
    CHECK(video::autoFilter("VIRTUALBOY") == Shader::Sharp);
    CHECK(video::autoFilter("UNKNOWN") == Shader::Default);

    CHECK(video::chooseShader("NES", false, HdQuality::High, "lcd", true).shader == Shader::LCD);
    CHECK(video::chooseShader("NES", false, HdQuality::High, "scale2x", true).shader == Shader::Scale2x);
    CHECK(video::chooseShader("NES", false, HdQuality::High, "auto", true).shader == Shader::CRT);

    CHECK(video::consoleSizes("PSX") == "320x240");
    CHECK(video::consoleSizes("SNES").empty());

    auto low = video::chooseShader("GBA", true, HdQuality::Low, "crt", true);
    CHECK(low.shader == Shader::CUT);
    CHECK(low.blendMinContrastEdge == 0.10f);
    CHECK(low.blendMaxContrastEdge == 0.60f);
    CHECK(low.blendMaxSharpness == 0.85f);

    auto medium = video::chooseShader("GBA", true, HdQuality::Medium, "crt", true);
    CHECK(medium.shader == Shader::CUT2);
    CHECK(medium.hardEdgesSearchMaxError == 0.75f);

    auto high = video::chooseShader("PSP", true, HdQuality::High, "crt", true);
    CHECK(high.shader == Shader::CUT3);
    CHECK(high.blendMaxSharpness == 0.75f);
    CHECK(high.hardEdgesSearchMaxError == 0.25f);

    // Without GLSL ES 3, HD mode is low quality.
    CHECK(video::chooseShader("PSP", true, HdQuality::High, "crt", false).shader == Shader::CUT);
}

TEST_CASE("Cheat list changes") {
    using cheats::Cheat;
    std::vector<Cheat> list = {
        {"Infinite lives", "AAAA", false, false},
        {"Infinite lives", "AAAA", true, false},
        {"Max money", "BBBB", false, true},
    };
    auto removed = cheats::removeCheats(list, {{"Infinite lives", "AAAA", true, true}});
    REQUIRE(removed.size() == 2);
    CHECK(removed[0].custom == false);
    CHECK(removed[1].description == "Max money");

    auto edited = cheats::editCheat(list, list[1], {"Lives", "CCCC", true, false});
    CHECK(edited[1].code == "CCCC");
    CHECK(edited[0] == list[0]);

    auto pinned = cheats::setPinned(list, {list[0]}, true);
    CHECK(pinned[0].pinned);
    CHECK_FALSE(pinned[1].pinned);
    auto unpinned = cheats::setPinned(list, {list[2]}, false);
    CHECK_FALSE(unpinned[2].pinned);

    CHECK(cheats::coreAppliesCheats("SNES9X"));
    CHECK_FALSE(cheats::coreAppliesCheats("STELLA"));
}

namespace {

void write(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path) << text;
}

} // namespace

TEST_CASE("Linux sensors") {
    using stats::LinuxSensors;
    CHECK(LinuxSensors::isCpuSensor("cpu-0-0-usr"));
    CHECK(LinuxSensors::isCpuSensor("coretemp core 0"));
    // AMD, and Intel's whole processor.
    CHECK(LinuxSensors::isCpuSensor("k10temp tctl"));
    CHECK(LinuxSensors::isCpuSensor("x86_pkg_temp"));
    CHECK_FALSE(LinuxSensors::isCpuSensor("battery"));
    CHECK_FALSE(LinuxSensors::isCpuSensor("socd"));
    CHECK_FALSE(LinuxSensors::isCpuSensor("gpu-cpu"));
    CHECK(LinuxSensors::isGpuSensor("mali-thermal"));
    CHECK(LinuxSensors::temperatureDivisor(45000) == 1000.0f);
    CHECK(LinuxSensors::temperatureDivisor(450) == 10.0f);
    CHECK(LinuxSensors::temperatureDivisor(45) == 1.0f);

    auto root = std::filesystem::temp_directory_path() / "lemuroid_sensors_test";
    std::filesystem::remove_all(root);
    write(root / "sys/class/thermal/thermal_zone0/type", "cpu-0-0\n");
    write(root / "sys/class/thermal/thermal_zone0/temp", "45000\n");
    write(root / "sys/class/thermal/thermal_zone1/type", "cpu-1-0\n");
    write(root / "sys/class/thermal/thermal_zone1/temp", "51500\n");
    write(root / "sys/class/thermal/thermal_zone2/type", "battery\n");
    write(root / "sys/class/thermal/thermal_zone2/temp", "90000\n");
    write(root / "sys/class/hwmon/hwmon0/name", "mali\n");
    write(root / "sys/class/hwmon/hwmon0/temp1_input", "61000\n");
    write(root / "sys/class/devfreq/13000000.mali/cur_freq", "400000000\n");
    write(root / "sys/class/devfreq/13000000.mali/max_freq", "800000000\n");
    write(root / "proc/self/statm", "1000 250 30 1 0 400 0\n");

    LinuxSensors sensors(root.string());
    CHECK(sensors.cpuTemperature() == doctest::Approx(51.5f));
    CHECK(sensors.gpuTemperature() == doctest::Approx(61.0f));
    CHECK(sensors.gpuUsage() == doctest::Approx(50.0f));
    CHECK(sensors.gpuUsageEstimated());
    CHECK(sensors.residentPages() == 250);

    // A load file wins over the clock.
    write(root / "sys/class/kgsl/kgsl-3d0/gpubusy", "  300  1200\n");
    LinuxSensors withLoad(root.string());
    CHECK(withLoad.gpuUsage() == doctest::Approx(25.0f));
    CHECK_FALSE(withLoad.gpuUsageEstimated());

    // Nothing to read: searched once, then not again for 10 samples.
    LinuxSensors none((root / "missing").string());
    CHECK_FALSE(none.cpuTemperature());
    CHECK_FALSE(none.gpuUsage());
    CHECK_FALSE(none.residentPages());
    std::filesystem::remove_all(root);
}
