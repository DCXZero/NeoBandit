// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <chrono>
#include <map>
#include <optional>
#include <string>

namespace app {

/**
 * The work and heat of the graphics card this app draws with, on Linux with open drivers (AMD, Intel, nouveau).
 * The kernel says which card it is in /proc/self/fdinfo.
 */
class LinuxGpu {
public:
    /** [root] is put before every path, for tests. */
    explicit LinuxGpu(std::string root = "") : root(std::move(root)) {}

    struct Reading {
        /** Percent: by every program, or if the driver only tells each program its own (Intel), by this one. */
        std::optional<float> usage;
        std::optional<float> temperature;
    };
    /** About once a second. */
    Reading read(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now());

private:
    std::string root;
    /** The last look, by card and engine: time or cycles it worked, and all its cycles where the driver counts them. */
    struct Count { double busy = 0, all = 0; };
    std::map<std::string, Count> before;
    std::chrono::steady_clock::time_point last;
};

} // namespace app
