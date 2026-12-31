// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <string>

class QString;

namespace app {

/** Where the engine's and the cores' messages go: a new file each time the app starts. One that ended in a crash becomes log-crash.txt. */
void openLog(const std::string& path);
/** The app ends, and it wasn't a crash. */
void closeLog();
/** Whether the screen may turn off by itself; not during a game played with a gamepad. For the calling thread. */
void keepScreenOn(bool on, unsigned long long window);

/** Opens the file's folder with the file selected. */
void showInFolder(const QString& path);
/** False in the Steam Deck's gaming mode: a folder would open where nobody sees it. */
bool hasFileManager();

void logLine(const std::string& text);

} // namespace app
