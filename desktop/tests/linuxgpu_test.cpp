// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "doctest.h"

#include <filesystem>
#include <fstream>

#include "linuxgpu.h"

namespace fs = std::filesystem;

namespace {

struct Files {
    fs::path root = fs::temp_directory_path() / "lemuroid-gpu-test";
    Files() { fs::remove_all(root); }
    ~Files() { fs::remove_all(root); }
    void put(const std::string& path, const std::string& text) const {
        fs::create_directories((root / path).parent_path());
        std::ofstream(root / path) << text;
    }
};

} // namespace

TEST_CASE("linux gpu: AMD, Intel and two cards") {
    const Files files;
    app::LinuxGpu gpu(files.root.string());
    const std::chrono::steady_clock::time_point start {};
    const auto after = [&](int seconds) { return gpu.read(start + std::chrono::seconds(100 + seconds)); };
    CHECK_FALSE(after(0).usage.has_value());

    SUBCASE("Intel: the app's own share") {
        const auto work = [&](const std::string& render) {
            files.put("proc/self/fdinfo/7", "pos:\t0\ndrm-driver:\ti915\ndrm-client-id:\t4\ndrm-pdev:\t0000:00:02.0\ndrm-engine-render:\t" + render + " ns\ndrm-engine-capacity-video:\t2\n");
            files.put("proc/self/fdinfo/8", "drm-client-id:\t4\ndrm-pdev:\t0000:00:02.0\ndrm-engine-render:\t" + render + " ns\n");
        };
        work("1000000000");
        CHECK_FALSE(after(1).usage.has_value());
        work("1250000000");
        CHECK(*after(2).usage == doctest::Approx(25));
        CHECK_FALSE(after(3).temperature.has_value());
    }
    SUBCASE("Intel's newer driver counts cycles") {
        files.put("proc/self/fdinfo/7", "drm-client-id: 4\ndrm-pdev: 0000:00:02.0\ndrm-cycles-rcs: 100\ndrm-total-cycles-rcs: 1000\n");
        files.put("sys/bus/pci/devices/0000:00:02.0/hwmon/hwmon3/temp2_input", "48000\n");
        after(1);
        files.put("proc/self/fdinfo/7", "drm-client-id: 4\ndrm-pdev: 0000:00:02.0\ndrm-cycles-rcs: 600\ndrm-total-cycles-rcs: 2000\n");
        const auto reading = after(2);
        CHECK(*reading.usage == doctest::Approx(50));
        CHECK(*reading.temperature == doctest::Approx(48));
    }
    SUBCASE("two cards: the one that draws") {
        const auto work = [&](const std::string& render) {
            files.put("proc/self/fdinfo/7", "drm-client-id: 4\ndrm-pdev: 0000:05:00.0\ndrm-engine-gfx: 5000 ns\n");
            files.put("proc/self/fdinfo/9", "drm-client-id: 6\ndrm-pdev: 0000:03:00.0\ndrm-engine-gfx: " + render + " ns\n");
        };
        files.put("sys/bus/pci/devices/0000:05:00.0/gpu_busy_percent", "3\n");
        files.put("sys/bus/pci/devices/0000:03:00.0/gpu_busy_percent", "71\n");
        files.put("sys/bus/pci/devices/0000:03:00.0/hwmon/hwmon5/temp1_input", "66000\n");
        work("1000");
        after(1);
        work("500001000");
        const auto reading = after(2);
        CHECK(*reading.usage == doctest::Approx(71));
        CHECK(*reading.temperature == doctest::Approx(66));
    }
}
