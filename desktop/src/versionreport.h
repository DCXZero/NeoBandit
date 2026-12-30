// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QString>

#include <vector>

#include "controls.h"

namespace app {

class Settings;

/** This version and the computer, a line for each: how the log starts. In English, and with nothing about who uses it. */
QString computerReport();

/** With the graphics, the gamepads and the UI in use: for who is told of a problem. */
QString versionReport(const Settings& settings, const std::vector<Controls::Gamepad>& gamepads, bool fullScreenUi);

} // namespace app
