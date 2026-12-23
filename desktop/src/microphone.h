// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <string>
#include <vector>

#include "libretro.h"

namespace app {

/** The computer's microphones, by name. */
std::vector<std::string> microphones();

/** What chooseMicrophone() takes besides a name: the system's own choice, and none. */
inline const std::string DEFAULT_MICROPHONE, NO_MICROPHONE = "off";

/** For the games, from the next time one listens. One that isn't connected: the system's. From any thread. */
void chooseMicrophone(const std::string& name);

/** For the cores. Recording starts the first time a game listens, not with the game. */
void fillMicrophoneInterface(retro_microphone_interface& microphone);

} // namespace app
