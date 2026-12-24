// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "bindings.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <charconv>

#include "keys.h"
#include "translate.h"

namespace app {

namespace {

struct Name {
    const char *id, *name;
};

constexpr std::array<Name, ACTIONS> NAMES = {{
    {"b", "B"}, {"y", "Y"}, {"select", "Select"}, {"start", "Start"}, {"up", later("Up")}, {"down", later("Down")}, {"left", later("Left")}, {"right", later("Right")},
    {"a", "A"}, {"x", "X"}, {"l", "L"}, {"r", "R"}, {"l2", "L2"}, {"r2", "R2"}, {"l3", "L3"}, {"r3", "R3"},
    {"left_stick_left", later("Left")}, {"left_stick_right", later("Right")}, {"left_stick_up", later("Up")}, {"left_stick_down", later("Down")},
    {"right_stick_left", later("Left")}, {"right_stick_right", later("Right")}, {"right_stick_up", later("Up")}, {"right_stick_down", later("Down")},
    {"playstation_cross", later("Cross")}, {"playstation_circle", later("Circle")}, {"playstation_square", later("Square")}, {"playstation_triangle", later("Triangle")},
    {"n64_a", later("A on Nintendo 64")}, {"n64_b", later("B on Nintendo 64")}, {"n64_z", later("Z on Nintendo 64")},
    {"arcade_a", "A"}, {"arcade_b", "B"}, {"arcade_c", "C"}, {"arcade_d", "D"}, {"arcade_e", "E"}, {"arcade_f", "F"},
    {"menu", later("Game menu")}, {"fast_forward", later("Fast-forward (hold)")}, {"fast_forward_toggle", later("Fast-forward on/off")}, {"turbo", later("Turbo (hold)")}, {"save_state", later("Save state")}, {"load_state", later("Load state")},
    {"next_slot", later("Next state slot")}, {"screenshot", later("Screenshot")}, {"mute", later("Mute")}, {"next_filter", later("Next video filter")}, {"show_fps", later("Show FPS")},
    {"cheats", later("Cheats")}, {"pause", later("Pause")}, {"next_disc", later("Next disc")}, {"full_screen", later("Full screen")},
}};

Bindings make(std::initializer_list<std::pair<Action, std::vector<int>>> list) {
    Bindings bindings;
    for (const auto& [action, codes] : list) bindings.codes[size_t(action)] = codes;
    return bindings;
}

} // namespace

const char* actionId(Action action) { return NAMES[size_t(action)].id; }
QString actionName(Action action) {
    const auto name = tl(NAMES[size_t(action)].name);
    return action >= Action::ArcadeA && action <= Action::ArcadeF ? name + " (" + tl("Arcade") + ')' : name;
}

KeySet keySetOf(const std::string& systemId) {
    if (systemId == "FBNEO") return KeySet::Fbneo;
    if (systemId == "MAME2003PLUS") return KeySet::Mame;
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
        {Action::ArcadeA, {SDL_SCANCODE_Z, SDL_SCANCODE_J}}, {Action::ArcadeB, {SDL_SCANCODE_X, SDL_SCANCODE_K}}, {Action::ArcadeC, {SDL_SCANCODE_C, SDL_SCANCODE_L}},
        {Action::ArcadeD, {SDL_SCANCODE_V, SDL_SCANCODE_U}}, {Action::ArcadeE, {SDL_SCANCODE_B, SDL_SCANCODE_I}}, {Action::ArcadeF, {SDL_SCANCODE_N, SDL_SCANCODE_O}},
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
        {Action::NextSlot, {SDL_SCANCODE_F7}}, {Action::Screenshot, {SDL_SCANCODE_F8}},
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
    return name != nullptr && *name != 0 ? tls(name) : tl("Key %1").arg(code).toStdString();
}

std::string gamepadCodeName(int code) {
    if (code >= FIRST_AXIS_CODE) {
        const bool positive = (code - FIRST_AXIS_CODE) % 2 != 0;
        switch ((code - FIRST_AXIS_CODE) / 2) {
            case SDL_GAMEPAD_AXIS_LEFTX: return positive ? tls("Left stick right") : tls("Left stick left");
            case SDL_GAMEPAD_AXIS_LEFTY: return positive ? tls("Left stick down") : tls("Left stick up");
            case SDL_GAMEPAD_AXIS_RIGHTX: return positive ? tls("Right stick right") : tls("Right stick left");
            case SDL_GAMEPAD_AXIS_RIGHTY: return positive ? tls("Right stick down") : tls("Right stick up");
            case SDL_GAMEPAD_AXIS_LEFT_TRIGGER: return tls("Left trigger");
            case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: return tls("Right trigger");
            default: break;
        }
    }
    switch (code) {
        // Xbox, PlayStation: the same place.
        case SDL_GAMEPAD_BUTTON_SOUTH: return tls("Bottom (A, \u2715)");
        case SDL_GAMEPAD_BUTTON_EAST: return tls("Right (B, \u25CB)");
        case SDL_GAMEPAD_BUTTON_WEST: return tls("Left (X, \u25A1)");
        case SDL_GAMEPAD_BUTTON_NORTH: return tls("Top (Y, \u25B3)");
        case SDL_GAMEPAD_BUTTON_BACK: return tls("Back, Share");
        case SDL_GAMEPAD_BUTTON_GUIDE: return tls("Guide, PS");
        case SDL_GAMEPAD_BUTTON_START: return tls("Start, Options");
        case SDL_GAMEPAD_BUTTON_LEFT_STICK: return tls("Left stick press");
        case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return tls("Right stick press");
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return tls("Left shoulder");
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return tls("Right shoulder");
        case SDL_GAMEPAD_BUTTON_DPAD_UP: return tls("D-pad up");
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return tls("D-pad down");
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return tls("D-pad left");
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return tls("D-pad right");
        case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1: return tls("Right paddle 1");
        case SDL_GAMEPAD_BUTTON_LEFT_PADDLE1: return tls("Left paddle 1");
        case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2: return tls("Right paddle 2");
        case SDL_GAMEPAD_BUTTON_LEFT_PADDLE2: return tls("Left paddle 2");
        case SDL_GAMEPAD_BUTTON_TOUCHPAD: return tls("Touchpad press");
        default: return tl("Button %1").arg(code).toStdString();
    }
}

} // namespace app
