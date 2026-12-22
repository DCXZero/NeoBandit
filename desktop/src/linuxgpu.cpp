// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "linuxgpu.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

namespace app {

namespace {

namespace fs = std::filesystem;

std::optional<double> numberIn(const fs::path& file) {
    std::ifstream stream(file);
    double value = 0;
    if (!(stream >> value)) return std::nullopt;
    return value;
}

} // namespace

LinuxGpu::Reading LinuxGpu::read(std::chrono::steady_clock::time_point now) {
    // "drm-pdev: 0000:03:00.0", "drm-engine-render: 123456 ns"; the newest Intel driver counts cycles instead.
    std::map<std::string, Count> counts;
    std::map<std::string, double> work;
    std::set<std::string> seen;
    std::error_code error;
    for (fs::directory_iterator it(root + "/proc/self/fdinfo", error), end; !error && it != end; it.increment(error)) {
        std::ifstream file(it->path());
        std::string line, card, client;
        std::map<std::string, Count> engines;
        while (std::getline(file, line)) {
            std::istringstream words(line);
            std::string key, value;
            if (!(words >> key >> value) || !key.starts_with("drm-")) continue;
            const auto rest = [&](const char* start) { return key.substr(std::char_traits<char>::length(start), key.size() - std::char_traits<char>::length(start) - 1); };
            const auto amount = [&] { return std::strtod(value.c_str(), nullptr); };
            if (key == "drm-pdev:") card = value;
            else if (key == "drm-client-id:") client = value;
            else if (key.starts_with("drm-engine-capacity-")) continue;
            else if (key.starts_with("drm-engine-")) engines[rest("drm-engine-")].busy = amount();
            else if (key.starts_with("drm-cycles-")) engines[rest("drm-cycles-")].busy = amount();
            else if (key.starts_with("drm-total-cycles-")) engines[rest("drm-total-cycles-")].all = amount();
        }
        // The same client can have several files.
        if (card.empty() || !seen.insert(card + ' ' + client).second) continue;
        work.emplace(card, 0);
        for (const auto& [engine, count] : engines) {
            auto& sum = counts[card + ' ' + engine];
            sum.busy += count.busy;
            sum.all = std::max(sum.all, count.all);
        }
    }

    const double passed = std::chrono::duration<double, std::nano>(now - last).count();
    for (const auto& [name, count] : counts) {
        const auto old = before.find(name);
        if (old == before.end()) continue;
        const double all = count.all > 0 ? count.all - old->second.all : passed;
        if (all <= 0) continue;
        auto& most = work[name.substr(0, name.find(' '))];
        // A card's busiest part, as on Windows.
        most = std::max(most, std::clamp((count.busy - old->second.busy) * 100 / all, 0.0, 100.0));
    }
    const bool measured = !before.empty();
    before = std::move(counts);
    last = now;

    // With two cards, the one that works for the app: the other only shows the picture.
    const auto card = std::max_element(work.begin(), work.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    if (card == work.end()) return {};
    Reading reading;
    const fs::path device = root + "/sys/bus/pci/devices/" + card->first;
    if (const auto busy = numberIn(device / "gpu_busy_percent")) reading.usage = float(std::clamp(*busy, 0.0, 100.0));
    else if (measured && std::ranges::any_of(before, [&](const auto& count) { return count.first.starts_with(card->first); })) reading.usage = float(card->second);
    for (fs::directory_iterator it(device / "hwmon", error), end; !error && it != end; it.increment(error)) {
        // The first is the chip's; Intel's newest driver starts at the second.
        for (const char* name : {"temp1_input", "temp2_input"}) {
            const auto value = numberIn(it->path() / name);
            if (value && *value > 0 && !reading.temperature) reading.temperature = float(*value / 1000);
        }
    }
    return reading;
}

} // namespace app
