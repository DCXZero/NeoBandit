// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "bindings.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <charconv>

#include "keys.h"

namespace app {

namespace {

struct Name {
    const char *id, *name;
};

constexpr std::array<Name, ACTIONS> NAMES = {{
    {"b", "B"}, {"y", "Y"}, {"select", "Select"}, {"start", "Start"}, {"up", "Up"}, {"down", "Down"}, {"left", "Left"}, {"right", "Right"},
    {"a", "A"}, {"x", "X"}, {"l", "L"}, {"r", "R"}, {"l2", "L2"}, {"r2", "R2"}, {"l3", "L3"}, {"r3", "R3"},
    {"left_stick_left", "Left"}, {"left_stick_right", "Right"}, {"left_stick_up", "Up"}, {"left_stick_down", "Down"},
    {"right_stick_left", "Left"}, {"right_stick_right", "Right"}, {"right_stick_up", "Up"}, {"right_stick_down", "Down"},
    {"playstation_cross", "Cross"}, {"playstation_circle", "Circle"}, {"playstation_square", "Square"}, {"playstation_triangle", "Triangle"},
    {"n64_a", "A on Nintendo 64"}, {"n64_b", "B on Nintendo 64"}, {"n64_z", "Z on Nintendo 64"},
    {"menu", "Game menu"}, {"fast_forward", "Fast-forward (hold)"}, {"fast_forward_toggle", "Fast-forward on/off"}, {"turbo", "Turbo (hold)"}, {"save_state", "Save state"}, {"load_state", "Load state"},
    {"next_slot", "Next state slot"}, {"screenshot", "Screenshot"}, {"mute", "Mute"}, {"next_filter", "Next video filter"}, {"show_fps", "Show FPS"},
    {"cheats", "Cheats"}, {"pause", "Pause"}, {"next_disc", "Next disc"}, {"full_screen", "Full screen"},
}};

Bindings make(std::initializer_list<std::pair<Action, std::vector<int>>> list) {
    Bindings bindings;
    for (const auto& [action, codes] : list) bindings.codes[size_t(action)] = codes;
    return bindings;
}

} // namespace

const char* actionId(Action action) { return NAMES[size_t(action)].id; }
const char* actionName(Action action) { return NAMES[size_t(action)].name; }

KeySet keySetOf(const std::string& systemId) {
    if (systemId == "PSX" || systemId == "PSP") return KeySet::PlayStation;
    return systemId == "N64" ? KeySet::Nintendo64 : KeySet::Common;
}

static const auto ALL = [] {
    std::array<Action, ACTIONS> actions {};
    for (int i = 0; i < ACTIONS; i++) actions[size_t(i)] = Action(i);
    return actions;
}();

const Action* Bindings::find(int code) const {
    for (const auto& action : ALL) if (std::ranges::count(of(action), code) > 0) return &action;
    return nullptr;
}

const Action* Bindings::set(Action action, size_t index, int code) {
    const Action* before = nullptr;
    for (const auto& other : ALL) {
        if (!canShareKeys(action, other) && std::erase(codes[size_t(other)], code) > 0 && other != action) before = &other;
    }
    auto& own = codes[size_t(action)];
    if (index < own.size()) own[index] = code;
    else if (own.size() < MOST) own.push_back(code);
    else own.back() = code;
    return before;
}

const Bindings& defaultKeys() {
    static const auto keys = make({
        {Action::A, {SDL_SCANCODE_Z, SDL_SCANCODE_L}}, {Action::B, {SDL_SCANCODE_X, SDL_SCANCODE_K}},
        {Action::Y, {SDL_SCANCODE_C, SDL_SCANCODE_J}}, {Action::X, {SDL_SCANCODE_V, SDL_SCANCODE_I}},
        {Action::Cross, {SDL_SCANCODE_Z, SDL_SCANCODE_K}}, {Action::Square, {SDL_SCANCODE_X, SDL_SCANCODE_J}},
        {Action::Circle, {SDL_SCANCODE_C, SDL_SCANCODE_L}}, {Action::Triangle, {SDL_SCANCODE_V, SDL_SCANCODE_I}},
        {Action::N64A, {SDL_SCANCODE_Z, SDL_SCANCODE_K}}, {Action::N64B, {SDL_SCANCODE_X, SDL_SCANCODE_J}}, {Action::N64Z, {SDL_SCANCODE_C, SDL_SCANCODE_L}},
        {Action::L, {SDL_SCANCODE_Q}}, {Action::R, {SDL_SCANCODE_E}}, {Action::L2, {SDL_SCANCODE_1}}, {Action::R2, {SDL_SCANCODE_2}},
        {Action::L3, {SDL_SCANCODE_3}}, {Action::R3, {SDL_SCANCODE_4}},
        {Action::Start, {SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER}}, {Action::Select, {SDL_SCANCODE_RSHIFT, SDL_SCANCODE_BACKSPACE}},
        {Action::Left, {SDL_SCANCODE_LEFT}}, {Action::Right, {SDL_SCANCODE_RIGHT}}, {Action::Up, {SDL_SCANCODE_UP}}, {Action::Down, {SDL_SCANCODE_DOWN}},
        {Action::LeftStickLeft, {SDL_SCANCODE_A}}, {Action::LeftStickRight, {SDL_SCANCODE_D}},
        {Action::LeftStickUp, {SDL_SCANCODE_W}}, {Action::LeftStickDown, {SDL_SCANCODE_S}},
        {Action::RightStickLeft, {SDL_SCANCODE_KP_4}}, {Action::RightStickRight, {SDL_SCANCODE_KP_6}},
        {Action::RightStickUp, {SDL_SCANCODE_KP_8}}, {Action::RightStickDown, {SDL_SCANCODE_KP_2}},
        {Action::Menu, {SDL_SCANCODE_ESCAPE, SDL_SCANCODE_F1}}, {Action::FastForward, {SDL_SCANCODE_SPACE}}, {Action::FastForwardToggle, {SDL_SCANCODE_TAB}},
        {Action::Turbo, {SDL_SCANCODE_T}}, {Action::NextFilter, {SDL_SCANCODE_F2}}, {Action::ShowFps, {SDL_SCANCODE_F3}},
        {Action::Cheats, {SDL_SCANCODE_F4}}, {Action::SaveState, {SDL_SCANCODE_F5}}, {Action::LoadState, {SDL_SCANCODE_F6}},
        {Action::NextSlot, {SDL_SCANCODE_F7}}, {Action::Screenshot, {SDL_SCANCODE_F8}}, {Action::Mute, {SDL_SCANCODE_F10}},
        {Action::FullScreen, {SDL_SCANCODE_F11}},
    });
    return keys;
}

const Bindings& defaultButtons() {
    static const auto buttons = make({
        {Action::B, {SDL_GAMEPAD_BUTTON_SOUTH}}, {Action::A, {SDL_GAMEPAD_BUTTON_EAST}},
        {Action::Y, {SDL_GAMEPAD_BUTTON_WEST}}, {Action::X, {SDL_GAMEPAD_BUTTON_NORTH}},
        {Action::L, {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER}}, {Action::R, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER}},
        {Action::L2, {axisCode(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, true)}}, {Action::R2, {axisCode(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true)}},
        {Action::L3, {SDL_GAMEPAD_BUTTON_LEFT_STICK}}, {Action::R3, {SDL_GAMEPAD_BUTTON_RIGHT_STICK}},
        {Action::Start, {SDL_GAMEPAD_BUTTON_START}}, {Action::Select, {SDL_GAMEPAD_BUTTON_BACK}}, {Action::Menu, {SDL_GAMEPAD_BUTTON_GUIDE}},
        {Action::Left, {SDL_GAMEPAD_BUTTON_DPAD_LEFT}}, {Action::Right, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT}},
        {Action::Up, {SDL_GAMEPAD_BUTTON_DPAD_UP}}, {Action::Down, {SDL_GAMEPAD_BUTTON_DPAD_DOWN}},
        {Action::LeftStickLeft, {axisCode(SDL_GAMEPAD_AXIS_LEFTX, false)}}, {Action::LeftStickRight, {axisCode(SDL_GAMEPAD_AXIS_LEFTX, true)}},
        {Action::LeftStickUp, {axisCode(SDL_GAMEPAD_AXIS_LEFTY, false)}}, {Action::LeftStickDown, {axisCode(SDL_GAMEPAD_AXIS_LEFTY, true)}},
        {Action::RightStickLeft, {axisCode(SDL_GAMEPAD_AXIS_RIGHTX, false)}}, {Action::RightStickRight, {axisCode(SDL_GAMEPAD_AXIS_RIGHTX, true)}},
        {Action::RightStickUp, {axisCode(SDL_GAMEPAD_AXIS_RIGHTY, false)}}, {Action::RightStickDown, {axisCode(SDL_GAMEPAD_AXIS_RIGHTY, true)}},
    });
    return buttons;
}

std::string encodeCodes(const std::vector<int>& codes) {
    std::string text;
    for (const int code : codes) text += (text.empty() ? "" : ",") + std::to_string(code);
    return text;
}

std::vector<int> decodeCodes(const std::string& text) {
    std::vector<int> codes;
    const char* end = text.data() + text.size();
    for (const char* at = text.data(); at < end && codes.size() < Bindings::MOST;) {
        int code = -1;
        const auto read = std::from_chars(at, end, code);
        if (read.ec == std::errc() && code >= 0 && code < SDL_SCANCODE_COUNT && std::ranges::count(codes, code) == 0) codes.push_back(code);
        at = std::find(read.ptr, end, ',');
        if (at < end) at++;
    }
    return codes;
}

std::string keyName(int code) {
    const auto place = SDL_Scancode(code);
    // SDL calls it Return.
    if (place == SDL_SCANCODE_RETURN) return "Enter";
    // As on the key.
    if (place == SDL_SCANCODE_ESCAPE) return "Esc";
    if (const auto written = writtenOn(place); !written.empty()) return written;
    const char* name = SDL_GetScancodeName(place);
    return name != nullptr && *name != 0 ? name : "Key " + std::to_string(code);
}

std::string gamepadCodeName(int code) {
    if (code >= FIRST_AXIS_CODE) {
        const bool positive = (code - FIRST_AXIS_CODE) % 2 != 0;
        switch ((code - FIRST_AXIS_CODE) / 2) {
            case SDL_GAMEPAD_AXIS_LEFTX: return positive ? "Left stick right" : "Left stick left";
            case SDL_GAMEPAD_AXIS_LEFTY: return positive ? "Left stick down" : "Left stick up";
            case SDL_GAMEPAD_AXIS_RIGHTX: return positive ? "Right stick right" : "Right stick left";
            case SDL_GAMEPAD_AXIS_RIGHTY: return positive ? "Right stick down" : "Right stick up";
            case SDL_GAMEPAD_AXIS_LEFT_TRIGGER: return "Left trigger";
            case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: return "Right trigger";
            default: break;
        }
    }
    switch (code) {
        // Xbox, PlayStation: the same place.
        case SDL_GAMEPAD_BUTTON_SOUTH: return "Bottom (A, \u2715)";
        case SDL_GAMEPAD_BUTTON_EAST: return "Right (B, \u25CB)";
        case SDL_GAMEPAD_BUTTON_WEST: return "Left (X, \u25A1)";
        case SDL_GAMEPAD_BUTTON_NORTH: return "Top (Y, \u25B3)";
        case SDL_GAMEPAD_BUTTON_BACK: return "Back, Share";
        case SDL_GAMEPAD_BUTTON_GUIDE: return "Guide, PS";
        case SDL_GAMEPAD_BUTTON_START: return "Start, Options";
        case SDL_GAMEPAD_BUTTON_LEFT_STICK: return "Left stick press";
        case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "Right stick press";
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "Left shoulder";
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "Right shoulder";
        case SDL_GAMEPAD_BUTTON_DPAD_UP: return "D-pad up";
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "D-pad down";
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "D-pad left";
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "D-pad right";
        case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1: return "Right paddle 1";
        case SDL_GAMEPAD_BUTTON_LEFT_PADDLE1: return "Left paddle 1";
        case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2: return "Right paddle 2";
        case SDL_GAMEPAD_BUTTON_LEFT_PADDLE2: return "Left paddle 2";
        case SDL_GAMEPAD_BUTTON_TOUCHPAD: return "Touchpad press";
        default: return "Button " + std::to_string(code);
    }
}

} // namespace app
