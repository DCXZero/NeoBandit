// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <SDL3/SDL.h>

#include <chrono>
#include <optional>

#include "bigscreen/ui.h"

namespace app {

/** Gamepads' buttons as the full-screen UI's: always the same ones, whatever they do in games. Held, a direction repeats. */
class MenuButtons {
public:
    using Clock = std::chrono::steady_clock;

    /** What was pressed in [event], if anything. */
    std::optional<bigscreen::Button> pressed(const SDL_Event& event, Clock::time_point now);
    /** What is held for long enough to count again. */
    std::optional<bigscreen::Button> repeated(Clock::time_point now);
    void releaseAll() { held.reset(); }

private:
    struct Held {
        bigscreen::Button button;
        SDL_JoystickID gamepad;
        /** Of the button, or the axis past them. */
        int source;
        Clock::time_point next;
    };
    std::optional<bigscreen::Button> press(bigscreen::Button button, SDL_JoystickID gamepad, int source, Clock::time_point now);
    void release(SDL_JoystickID gamepad, int source);

    std::optional<Held> held;
};

} // namespace app
