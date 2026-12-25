// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QString>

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
    /** The same for the Nintendo 64's, which on the RetroPad are B, Y and L2. */
    N64A, N64B, N64Z,
    /** The six of an arcade machine: which of the RetroPad's they are depends on the core and the game. */
    ArcadeA, ArcadeB, ArcadeC, ArcadeD, ArcadeE, ArcadeF,
    Menu, FastForward, FastForwardToggle, Turbo, SaveState, LoadState, NextSlot, Screenshot, Mute, NextFilter, ShowFps, Cheats, Pause, NextDisc, FullScreen,
};
constexpr int ACTIONS = int(Action::FullScreen) + 1;
constexpr int RETROPAD_BUTTONS = 16;
constexpr int FIRST_SHORTCUT = int(Action::Menu);

constexpr bool isShortcut(Action action) { return int(action) >= FIRST_SHORTCUT; }

/** Consoles whose controllers are so different that some buttons have keys of their own. */
enum class KeySet { Common, PlayStation, Nintendo64, Fbneo, FbneoSix, Mame };
KeySet keySetOf(const std::string& systemId);
constexpr bool isArcade(KeySet set) { return set >= KeySet::Fbneo; }
constexpr bool isArcade(Action action) { return action >= Action::ArcadeA && action <= Action::ArcadeF; }
/** "A" to "F", as on the machine. */
inline QString arcadeName(Action action) { return QString(QChar('A' + int(action) - int(Action::ArcadeA))); }

/** The action whose keys press a console's [button] (the RetroPad's). */
constexpr Action keyedAs(Action button, KeySet set) {
    if (set == KeySet::PlayStation) {
        switch (button) {
            case Action::B: return Action::Cross;
            case Action::A: return Action::Circle;
            case Action::Y: return Action::Square;
            case Action::X: return Action::Triangle;
            default: return button;
        }
    }
    if (set == KeySet::Nintendo64) {
        switch (button) {
            case Action::B: return Action::N64A;
            case Action::Y: return Action::N64B;
            case Action::L2: return Action::N64Z;
            default: return button;
        }
    }
    if (isArcade(set)) {
        // FBNeo puts the six of a fighting game as on the machine: punches above, kicks below.
        const bool six = set == KeySet::FbneoSix, mame = set == KeySet::Mame;
        switch (button) {
            case Action::B: return six ? Action::ArcadeD : Action::ArcadeA;
            case Action::A: return six ? Action::ArcadeE : Action::ArcadeB;
            case Action::Y: return six ? Action::ArcadeA : Action::ArcadeC;
            case Action::X: return six ? Action::ArcadeB : Action::ArcadeD;
            case Action::L: return six ? Action::ArcadeC : mame ? Action::ArcadeE : Action::ArcadeF;
            case Action::R: return six || mame ? Action::ArcadeF : Action::ArcadeE;
            default: return button;
        }
    }
    return button;
}
/** The Nintendo 64 has no A and X of the RetroPad: their keys are other buttons' there. */
constexpr bool hasKeys(Action button, KeySet set) { return set != KeySet::Nintendo64 || (button != Action::A && button != Action::X); }

/** Never used in the same game: they can have the same keys. */
constexpr bool canShareKeys(Action a, Action b) {
    constexpr int COMMON = 1, SONY = 2, N64 = 4, ARCADE = 8;
    const auto usedOn = [](Action action) {
        if (action == Action::A || action == Action::B || action == Action::X || action == Action::Y) return COMMON;
        if (action == Action::L || action == Action::R) return COMMON | SONY | N64;
        if (action == Action::L2) return COMMON | SONY | ARCADE;
        if (action >= Action::Cross && action <= Action::Triangle) return SONY;
        if (action >= Action::N64A && action <= Action::N64Z) return N64;
        if (isArcade(action)) return ARCADE;
        return COMMON | SONY | N64 | ARCADE;
    };
    return (usedOn(a) & usedOn(b)) == 0;
}

/** The name kept in the settings, and the one shown. */
const char* actionId(Action action);
QString actionName(Action action);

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
    /** The pictures of every gamepad's buttons (see Controls::Gamepad::style). Empty: each one's own. */
    std::string icons;
};

} // namespace app
