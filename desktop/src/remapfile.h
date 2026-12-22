// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include "datafolder.h"
#include "gamefile.h"
#include "input/remaps.h"

namespace app {

/**
 * The game's buttons in RetroArch's format: remaps/<core>/<game>.rmp in the app's folder, else the
 * app's own (the Metal Slug games').
 */
lemuroid::input::Remaps readRemaps(const GameFile& game, const DataFolder& data);

} // namespace app
