// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <SDL3/SDL.h>

class QKeyEvent;

namespace app {

/** The key as SDL gives it: its place on the keyboard, and the letter it writes. */
SDL_Event toSdl(const QKeyEvent& event, bool down);

} // namespace app
