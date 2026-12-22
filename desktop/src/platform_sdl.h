// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <string>

namespace app {

/** Where the engine's and the cores' messages go (a new file each time the app starts). */
void openLog(const std::string& path);
void logLine(const std::string& text);

} // namespace app
