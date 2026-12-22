// SPDX-License-Identifier: GPL-3.0-or-later

#include "sensors.h"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <utility>

namespace fs = std::filesystem;

namespace lemuroid::stats {

namespace {

constexpr const char* THERMAL_DIR = "/sys/class/thermal";
constexpr const char* HWMON_DIR = "/sys/class/hwmon";
constexpr const char* DEVFREQ_DIR = "/sys/class/devfreq";
constexpr int GPU_SEARCH_INTERVAL = 10;
constexpr int GPU_SEARCHES = 12;

const char* const CPU_SENSOR_WORDS[] = {"cpu", "soc", "cluster", "tsens", "mtktscpu", "apc", "big", "little", "coretemp", "core ",
    // AMD and Intel processors on desktop Linux.
    "k10temp", "zenpower", "x86_pkg_temp"};
const char* const NOT_CPU_SENSOR_WORDS[] = {"battery", "skin", "charger", "usb", "modem", "pa_", "xo", "bms", "case", "quiet", "wifi", "socd"};
const char* const GPU_DEVFREQ_WORDS[] = {"gpu", "mali", "kgsl", "g3d", "sgx", "pvr"};

const LinuxSensors::GpuSource GPU_LOAD_SOURCES[] = {
    {"/sys/class/kgsl/kgsl-3d0/gpu_busy_percentage", false, ""},
    {"/sys/class/kgsl/kgsl-3d0/gpubusy", true, ""},
    {"/sys/kernel/gpu/gpu_busy", false, ""},
    {"/sys/kernel/ged/hal/gpu_utilization", false, ""},
    {"/sys/module/ged/parameters/gpu_loading", false, ""},
    {"/sys/class/misc/mali0/device/utilization", false, ""},
    {"/sys/devices/platform/mali.0/utilization", false, ""},
};

bool has(const std::string& text, const char* word) { return text.find(word) != std::string::npos; }

template <size_t N>
bool hasAny(const std::string& text, const char* const (&words)[N]) {
    return std::any_of(std::begin(words), std::end(words), [&](const char* word) { return has(text, word); });
}

std::string lowercase(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return text;
}

std::string trim(const std::string& text) {
    const char* blanks = " \t\r\n\f\v";
    size_t start = text.find_first_not_of(blanks);
    if (start == std::string::npos) return "";
    size_t end = text.find_last_not_of(blanks);
    return text.substr(start, end - start + 1);
}

/** A whole number, the whole text (like Kotlin's toLongOrNull). */
std::optional<long long> parseLong(const std::string& text) {
    if (text.empty()) return std::nullopt;
    const char* begin = text.data();
    const char* end = begin + text.size();
    if (*begin == '+') begin++;
    long long value = 0;
    auto [rest, error] = std::from_chars(begin, end, value);
    if (error != std::errc() || rest != end || begin == end) return std::nullopt;
    return value;
}

/**
 * The entries of [folder] (under [root]), without [root], sorted by name (so the first source found
 * doesn't depend on the disk's order).
 */
std::vector<fs::path> entries(const std::string& root, const fs::path& folder) {
    std::vector<fs::path> result;
    std::error_code error;
    fs::directory_iterator it(root + folder.string(), error);
    if (error) return result;
    for (; !error && it != fs::directory_iterator(); it.increment(error)) {
        result.push_back(folder / it->path().filename());
    }
    std::sort(result.begin(), result.end());
    return result;
}

} // namespace

LinuxSensors::LinuxSensors(std::string rootPath) : root(std::move(rootPath)), gpuSearchesLeft(GPU_SEARCHES) {
    // Temperature sensors with what they measure: thermal zones (their type), then hwmon sensors (the
    // chip's name and the sensor's label), for devices that only have one of the two.
    std::vector<std::pair<std::string, std::string>> sensors;
    for (const auto& zone : entries(root, THERMAL_DIR)) {
        if (zone.filename().string().rfind("thermal_zone", 0) != 0) continue;
        if (auto type = readText((zone / "type").string())) sensors.emplace_back((zone / "temp").string(), lowercase(*type));
    }
    for (const auto& chip : entries(root, HWMON_DIR)) {
        std::string chipName = lowercase(readText((chip / "name").string()).value_or(""));
        for (const auto& input : entries(root, chip)) {
            std::string name = input.filename().string();
            const std::string suffix = "_input";
            if (name.rfind("temp", 0) != 0 || name.size() < suffix.size() ||
                name.compare(name.size() - suffix.size(), suffix.size(), suffix) != 0) {
                continue;
            }
            std::string labelName = name.substr(0, name.size() - suffix.size()) + "_label";
            std::string label = lowercase(readText((chip / labelName).string()).value_or(""));
            sensors.emplace_back(input.string(), chipName + " " + label);
        }
    }
    for (const auto& [path, name] : sensors) {
        if (isGpuSensor(name)) gpuSensors.push_back(path);
        if (isCpuSensor(name)) cpuSensors.push_back(path);
    }
}

bool LinuxSensors::isGpuSensor(const std::string& name) { return has(name, "gpu") || has(name, "mali"); }

bool LinuxSensors::isCpuSensor(const std::string& name) {
    return hasAny(name, CPU_SENSOR_WORDS) && !hasAny(name, NOT_CPU_SENSOR_WORDS) && !isGpuSensor(name);
}

float LinuxSensors::temperatureDivisor(long long firstReading) {
    // Sensors give millidegrees (the kernel's unit), some old ones tenths or whole degrees. A first
    // reading of at least 10000 is millidegrees (a device isn't below 10 °C), one over 150 tenths.
    if (firstReading >= 10000) return 1000.0f;
    if (firstReading > 150) return 10.0f;
    return 1.0f;
}

std::optional<float> LinuxSensors::cpuTemperature() { return maxTemperature(cpuSensors); }

std::optional<float> LinuxSensors::gpuTemperature() { return maxTemperature(gpuSensors); }

bool LinuxSensors::gpuUsageEstimated() const { return gpuSource && !gpuSource->maxPath.empty(); }

std::optional<float> LinuxSensors::gpuUsage() {
    if (gpuSource) return read(*gpuSource);
    // Searched again every 10 samples (about 10 s) for the first 2 minutes of each game while none is
    // found (a file can be empty or out of range for a moment, e.g. while the GPU is idle).
    if (gpuSearchesLeft <= 0 || gpuSearchWait-- > 0) return std::nullopt;
    gpuSearchWait = GPU_SEARCH_INTERVAL;
    gpuSearchesLeft--;
    std::vector<GpuSource> candidates(std::begin(GPU_LOAD_SOURCES), std::end(GPU_LOAD_SOURCES));
    auto clocks = clockSources();
    candidates.insert(candidates.end(), clocks.begin(), clocks.end());
    for (const auto& source : candidates) {
        if (auto value = read(source)) {
            gpuSource = source;
            return value;
        }
    }
    return std::nullopt;
}

std::optional<long long> LinuxSensors::residentPages() const {
    auto text = readText("/proc/self/statm");
    if (!text) return std::nullopt;
    std::istringstream fields(*text);
    std::string size, resident;
    if (!(fields >> size >> resident)) return std::nullopt;
    return parseLong(resident);
}

std::optional<std::string> LinuxSensors::readText(const std::string& path) const {
    std::ifstream file(root + path, std::ios::binary);
    if (!file) return std::nullopt;
    std::string text;
    char buffer[4096];
    // Bounded: these files are tiny; a broken one mustn't be read forever.
    while (text.size() < 65536 && file.read(buffer, sizeof(buffer)).gcount() > 0) {
        text.append(buffer, static_cast<size_t>(file.gcount()));
    }
    if (file.bad()) return std::nullopt;
    text = trim(text);
    if (text.empty()) return std::nullopt;
    return text;
}

std::optional<std::vector<long long>> LinuxSensors::readNumbers(const std::string& path) const {
    auto text = readText(path);
    if (!text) return std::nullopt;
    std::vector<long long> numbers;
    std::string part;
    auto flush = [&] {
        if (auto value = parseLong(trim(part))) numbers.push_back(*value);
        part.clear();
    };
    for (char c : *text) {
        if (c == ' ' || c == '%' || c == '\t' || c == '\n') flush();
        else part += c;
    }
    flush();
    return numbers;
}

std::optional<float> LinuxSensors::readTemperature(const std::string& path) {
    auto text = readText(path);
    if (!text) return std::nullopt;
    auto raw = parseLong(*text);
    if (!raw || *raw <= 0) return std::nullopt;
    // Each sensor's unit is fixed by its first reading, so a hot sensor can't change scale.
    auto [it, inserted] = divisors.emplace(path, 0.0f);
    if (inserted) it->second = temperatureDivisor(*raw);
    float celsius = static_cast<float>(*raw) / it->second;
    if (celsius < 1.0f || celsius > 150.0f) return std::nullopt;
    return celsius;
}

std::optional<float> LinuxSensors::maxTemperature(const std::vector<std::string>& sensors) {
    std::optional<float> result;
    for (const auto& sensor : sensors) {
        auto value = readTemperature(sensor);
        if (value && (!result || *value > *result)) result = value;
    }
    return result;
}

std::optional<float> LinuxSensors::read(const GpuSource& source) const {
    auto numbers = readNumbers(source.path);
    if (!numbers) return std::nullopt;
    float percent;
    if (!source.maxPath.empty()) {
        if (numbers->empty()) return std::nullopt;
        auto max = readNumbers(source.maxPath);
        if (!max || max->empty() || max->front() <= 0) return std::nullopt;
        // A boost clock can go a little over the listed top speed.
        percent = std::min(static_cast<float>(numbers->front()) * 100.0f / static_cast<float>(max->front()), 100.0f);
    } else if (source.busyAndTotal) {
        if (numbers->size() < 2) return std::nullopt;
        long long busy = (*numbers)[0];
        long long total = (*numbers)[1];
        percent = total > 0 ? static_cast<float>(busy) * 100.0f / static_cast<float>(total) : 0.0f;
    } else {
        if (numbers->empty()) return std::nullopt;
        percent = static_cast<float>(numbers->front());
    }
    if (percent < 0.0f || percent > 100.0f) return std::nullopt;
    return percent;
}

std::vector<LinuxSensors::GpuSource> LinuxSensors::clockSources() const {
    // A GPU's clock follows its load closely (unlike a CPU's), so its speed against its top speed is
    // a fair estimate; the overlay marks it with "~".
    std::vector<GpuSource> sources = {
        {"/sys/class/kgsl/kgsl-3d0/devfreq/cur_freq", false, "/sys/class/kgsl/kgsl-3d0/devfreq/max_freq"},
        {"/sys/class/kgsl/kgsl-3d0/gpuclk", false, "/sys/class/kgsl/kgsl-3d0/max_gpuclk"},
        // Amlogic (many Android TVs).
        {"/sys/class/mpgpu/cur_freq", false, "/sys/class/mpgpu/max_freq"},
    };
    for (const auto& dir : entries(root, DEVFREQ_DIR)) {
        std::string name = lowercase(dir.filename().string());
        if (!hasAny(name, GPU_DEVFREQ_WORDS) || has(name, "bus")) continue;
        std::string path = std::string(DEVFREQ_DIR) + "/" + dir.filename().string();
        sources.push_back({path + "/cur_freq", false, path + "/max_freq"});
    }
    return sources;
}

} // namespace lemuroid::stats
