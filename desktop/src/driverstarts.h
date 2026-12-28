// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <chrono>
#include <optional>
#include <string>
#include <utility>

namespace app {

/**
 * Some drivers, and the programs that draw over games, crash the whole app when Vulkan (or another API)
 * starts. The automatic choice counts its starts in a file until each one works, and after two crashes it isn't chosen for a month.
 */
class DriverStarts {
public:
    /** [name]: the API's, for the log. */
    DriverStarts(std::string file, std::string name) : file(std::move(file)), name(std::move(name)) {}
    /** False: better not. */
    bool begin();
    /** It has been drawing for a while, or stopped with no crash. */
    void worked();
    /** It didn't draw anything, so it isn't known yet: as before begin(). */
    void cancel();
    /** The driver doesn't get another chance. */
    void failed();
    /** When it began; null: nothing to find out. */
    const std::optional<std::chrono::steady_clock::time_point>& since() const { return begun; }

private:
    void write(int crashes);

    const std::string file, name;
    int before = 0;
    std::optional<std::chrono::steady_clock::time_point> begun;
};

} // namespace app
