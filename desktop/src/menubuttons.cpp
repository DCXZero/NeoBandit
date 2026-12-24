// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "menubuttons.h"

#include <cmath>

using bigscreen::Button;
using namespace std::chrono_literals;

namespace app {

std::optional<Button> MenuButtons::pressed(const SDL_Event& event, Clock::time_point now) {
    if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
        if (held && held->gamepad == event.gdevice.which) held.reset();
        return std::nullopt;
    }
    if (event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION) {
        const auto& axis = event.gaxis;
        const int source = SDL_GAMEPAD_BUTTON_COUNT + axis.axis;
        const float value = float(axis.value) / 32767;
        // Further to start than to stop: a stick isn't steady.
        const bool before = held && held->gamepad == axis.which && held->source == source;
        const bool past = std::abs(value) > (before ? 0.4f : 0.6f);
        Button button;
        switch (axis.axis) {
            case SDL_GAMEPAD_AXIS_LEFTX: button = value < 0 ? Button::Left : Button::Right; break;
            case SDL_GAMEPAD_AXIS_LEFTY: button = value < 0 ? Button::Up : Button::Down; break;
            case SDL_GAMEPAD_AXIS_LEFT_TRIGGER: button = Button::PageUp; break;
            case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: button = Button::PageDown; break;
            default: return std::nullopt;
        }
        if (!past) release(axis.which, source);
        else if (!before || held->button != button) return press(button, axis.which, source, now);
        return std::nullopt;
    }
    if (event.type != SDL_EVENT_GAMEPAD_BUTTON_DOWN && event.type != SDL_EVENT_GAMEPAD_BUTTON_UP) return std::nullopt;
    const auto& pad = event.gbutton;
    if (!pad.down) {
        release(pad.which, pad.button);
        return std::nullopt;
    }
    switch (pad.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP: return press(Button::Up, pad.which, pad.button, now);
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return press(Button::Down, pad.which, pad.button, now);
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return press(Button::Left, pad.which, pad.button, now);
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return press(Button::Right, pad.which, pad.button, now);
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return Button::PreviousTab;
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return Button::NextTab;
        case SDL_GAMEPAD_BUTTON_SOUTH: return Button::Accept;
        case SDL_GAMEPAD_BUTTON_EAST: return Button::Back;
        case SDL_GAMEPAD_BUTTON_WEST: return Button::Options;
        case SDL_GAMEPAD_BUTTON_NORTH: return Button::Favorite;
        case SDL_GAMEPAD_BUTTON_BACK: return Button::View;
        case SDL_GAMEPAD_BUTTON_START: case SDL_GAMEPAD_BUTTON_GUIDE: return Button::Menu;
        default: return std::nullopt;
    }
}

std::optional<Button> MenuButtons::press(Button button, SDL_JoystickID gamepad, int source, Clock::time_point now) {
    held = Held {button, gamepad, source, now + 400ms};
    return button;
}

void MenuButtons::release(SDL_JoystickID gamepad, int source) {
    if (held && held->gamepad == gamepad && held->source == source) held.reset();
}

std::optional<Button> MenuButtons::repeated(Clock::time_point now) {
    if (!held || now < held->next) return std::nullopt;
    held->next = now + 110ms;
    return held->button;
}

} // namespace app
