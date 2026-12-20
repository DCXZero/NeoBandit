// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: the Linux part of PerformanceStats.kt.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

/**
 * Numbers for the detailed FPS overlay that Linux kernels expose in /sys and /proc: temperatures and
 * GPU load. Used on Android and desktop Linux. Which files exist and can be read differs between
 * devices (vendor files and their permissions), so each value is empty when it can't be read.
 *
 * Not thread-safe: call it from one thread (about once a second).
 */
namespace lemuroid::stats {

class LinuxSensors {
public:
    /** [root] is put before every path (tests use a fake /sys); "" on a device. */
    explicit LinuxSensors(std::string root = "");

    /** The CPU's hottest readable sensor, in °C. */
    std::optional<float> cpuTemperature();
    /** The GPU's hottest readable sensor, in °C. */
    std::optional<float> gpuTemperature();
    /**
     * The whole device's GPU load in percent: from a vendor load file, or estimated from the GPU's
     * clock against its top clock ([gpuUsageEstimated]). Searched for during the first 2 minutes.
     */
    std::optional<float> gpuUsage();
    bool gpuUsageEstimated() const;

    /** This process's pages in memory (the second number of /proc/self/statm). */
    std::optional<long long> residentPages() const;

    struct GpuSource {
        std::string path;
        bool busyAndTotal = false;
        std::string maxPath; // a clock source when set
    };

    /** A sensor's kind from what it measures (its type, or hwmon chip name and label, lowercase). */
    static bool isCpuSensor(const std::string& name);
    static bool isGpuSensor(const std::string& name);
    /** The unit of a sensor, from its first reading: millidegrees, tenths, or degrees. */
    static float temperatureDivisor(long long firstReading);

private:
    std::string root;
    std::vector<std::string> cpuSensors;
    std::vector<std::string> gpuSensors;
    std::map<std::string, float> divisors;
    std::optional<GpuSource> gpuSource;
    int gpuSearchWait = 0;
    int gpuSearchesLeft;

    std::optional<std::string> readText(const std::string& path) const;
    std::optional<std::vector<long long>> readNumbers(const std::string& path) const;
    std::optional<float> readTemperature(const std::string& path);
    std::optional<float> maxTemperature(const std::vector<std::string>& sensors);
    std::optional<float> read(const GpuSource& source) const;
    std::vector<GpuSource> clockSources() const;
};

} // namespace lemuroid::stats
