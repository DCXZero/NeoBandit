// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: ButtonRemaps.kt.

#ifndef LEMUROID_SHARED_REMAPS_H
#define LEMUROID_SHARED_REMAPS_H

#include <map>
#include <string>
#include <vector>

/**
 * Per-game button remaps, from RetroArch's remap files (.rmp), named like RetroArch's:
 * <core folder>/<game file name without extension>.rmp, e.g. "FinalBurn Neo/mslug3.rmp". Each
 * platform looks for the file (the user's Lemuroid-S/remaps folder, then the app's own).
 *
 * Only RetroPad buttons are read ("input_playerN_btn_X = id"): button X of player N sends RetroPad
 * button id instead (-1: nothing). Buttons are libretro's RETRO_DEVICE_ID_JOYPAD_* ids (0-15).
 */
namespace lemuroid::input {

inline constexpr int NO_BUTTON = -1;

/** Per port (0 = player 1): button -> the button it sends instead, or NO_BUTTON. */
using Remaps = std::map<int, std::map<int, int>>;

Remaps parseRemaps(const std::string& text);

/** The folders a core's remaps can be in: RetroArch's name for it, then the core's display name. */
std::vector<std::string> remapFolders(const std::string& coreId);

} // namespace lemuroid::input

#endif //LEMUROID_SHARED_REMAPS_H
