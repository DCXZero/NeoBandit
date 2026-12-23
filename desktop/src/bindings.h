// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <array>
#include <map>
#include <string>
#include <vector>

/** What each key and gamepad button does. */
namespace app {

/** The game's buttons first, with libretro's numbers; then the sticks; then the app's own shortcuts. */
enum class Action {
    B, Y, Select, Start, Up, Down, Left, Right, A, X, L, R, L2, R2, L3, R3,
    LeftStickLeft, LeftStickRight, LeftStickUp, LeftStickDown,
    RightStickLeft, RightStickRight, RightStickUp, RightStickDown,
    /** The keys of B, A, Y and X on PlayStation; gamepads have them in the same places. */
    Cross, Circle, Square, Triangle,
    Menu, FastForward, FastForwardToggle, Turbo, SaveState, LoadState, NextSlot, Screenshot, Mute, NextFilter, ShowFps, Cheats, Pause, NextDisc, FullScreen,
};
constexpr int ACTIONS = int(Action::FullScreen) + 1;
constexpr int RETROPAD_BUTTONS = 16;
constexpr int FIRST_SHORTCUT = int(Action::Menu);

constexpr bool isShortcut(Action action) { return int(action) >= FIRST_SHORTCUT; }

/** The action whose keys press a console's [button] (the RetroPad's). */
constexpr Action keyedAs(Action button, bool playStation) {
    if (!playStation) return button;
    switch (button) {
        case Action::B: return Action::Cross;
        case Action::A: return Action::Circle;
        case Action::Y: return Action::Square;
        case Action::X: return Action::Triangle;
        default: return button;
    }
}
/** Never used in the same game: they can have the same keys. */
constexpr bool canShareKeys(Action a, Action b) {
    const auto face = [](Action action) { return action == Action::B || action == Action::A || action == Action::Y || action == Action::X; };
    const auto sony = [](Action action) { return action >= Action::Cross && action <= Action::Triangle; };
    return (face(a) && sony(b)) || (sony(a) && face(b));
}

/** The name kept in the settings, and the one shown. */
const char* actionId(Action action);
const char* actionName(Action action);

/**
 * The keys (SDL's scancodes: places on the keyboard, whatever is written on them) or gamepad buttons
 * (SDL's numbers, then the axes: see axisCode) of each action.
 */
struct Bindings {
    static constexpr size_t MOST = 2;

    std::array<std::vector<int>, ACTIONS> codes;

    const std::vector<int>& of(Action action) const { return codes[size_t(action)]; }
    /** What [code] does, or null. */
    const Action* find(int code) const;
    /** Puts [code] in [action]'s place [index], taking it away from any other action. Returns that one, or null. */
    const Action* set(Action action, size_t index, int code);

    bool operator==(const Bindings&) const = default;
};

/** WASD moves: the left stick, or the d-pad if the console has no stick (see Controls::send). The buttons are in a row
 *  for the arrows, and as on a controller for WASD. */
const Bindings& defaultKeys();
/** By place, as on the original controllers: B is the bottom button, A the right one. */
const Bindings& defaultButtons();

/** Half of a stick's or trigger's way, as if it were a button. */
constexpr int FIRST_AXIS_CODE = 100;
constexpr int axisCode(int axis, bool positive) { return FIRST_AXIS_CODE + axis * 2 + (positive ? 1 : 0); }

/** "29,40": as kept in the settings. Codes that can't be are left out. */
std::string encodeCodes(const std::vector<int>& codes);
std::vector<int> decodeCodes(const std::string& text);

/** What's written on the key, on the user's keyboard. */
std::string keyName(int code);
std::string gamepadCodeName(int code);

/** The user's choices, as the game's thread takes them. */
struct ControlsConfig {
    Bindings keyboard = defaultKeys();
    /** By kind of gamepad (Controls::Gamepad::id); the others use the default buttons. */
    std::map<std::string, Bindings> gamepads;
    /** From 0; less: nobody's. */
    int keyboardPlayer = 0;
    /** The same, for the gamepads the user chose it for, by Controls::Gamepad::key. The others take the players that are free. */
    std::map<std::string, int> players;
};

} // namespace app
