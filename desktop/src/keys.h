// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <SDL3/SDL.h>

#include <string>

class QKeyEvent;

namespace app {

/** The key as SDL gives it: its place on the keyboard, and the letter it writes. */
SDL_Event toSdl(const QKeyEvent& event, bool down);

/** The letter or sign the user's keyboard has in that place, as far as the system tells; else nothing. */
std::string writtenOn(SDL_Scancode place);

} // namespace app
