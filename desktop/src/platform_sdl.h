// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <string>

namespace app {

/** Where the engine's and the cores' messages go (a new file each time the app starts). */
void openLog(const std::string& path);
/** Whether the screen may turn off by itself; not during a game played with a gamepad. For the calling thread. */
void keepScreenOn(bool on, unsigned long long window);

void logLine(const std::string& text);

} // namespace app
