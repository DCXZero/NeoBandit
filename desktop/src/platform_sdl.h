// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <string>

class QString;

namespace app {

/** Where the engine's and the cores' messages go (a new file each time the app starts). */
void openLog(const std::string& path);
/** Whether the screen may turn off by itself; not during a game played with a gamepad. For the calling thread. */
void keepScreenOn(bool on, unsigned long long window);

/** Opens the file's folder with the file selected. */
void showInFolder(const QString& path);

void logLine(const std::string& text);

} // namespace app
