// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <bitset>
#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "bindings.h"
#include "catalog/catalog.h"
#include "input/remaps.h"
#include "input/turbo.h"
#include "notice.h"

namespace app {

/**
 * Keyboard, gamepads and mouse to the game's controllers. Each is the player's that the user chose; else
 * gamepads take the players that are free, the first one player 1, and the keyboard is player 1's too. What each key and button does is the user's choice (see bindings.h).
 */
class Controls {
public:
    static constexpr int PLAYERS = 4, NOBODY = -1;

    /** A gamepad that is plugged in. */
    struct Gamepad {
        /** From 0, or NOBODY. */
        int player = 0;
        /** Its maker and model: the same for the same kind of gamepad, by cable or not. */
        std::string id, name;
        /** The pictures of its buttons (resources/buttons): "xbox", "playstation", "switch", or "generic" for places instead of letters. */
        std::string style = "generic";
        /** This one's, among others of its kind. */
        std::string key;
        /** From 1, among those of its kind. */
        int number = 1;
    };

    /** How a gamepad is held now. */
    struct GamepadState {
        /** By SDL's number. */
        uint32_t buttons = 0;
        /** By SDL's number: sticks from -1 to 1, triggers from 0. */
        std::array<float, SDL_GAMEPAD_AXIS_COUNT> axes {};
        bool down(int button) const { return (buttons >> button & 1) != 0; }
        bool operator==(const GamepadState&) const = default;
    };

    /** Gamepad::style of the one that sent an event. */
    std::string styleOf(SDL_JoystickID id) const;

    ~Controls();

    /** Of the gamepads of this kind: with two of them, whatever either does. */
    GamepadState stateOf(const std::string& id) const;
    void setConfig(ControlsConfig config);
    std::vector<Gamepad> gamepads() const;

    /** A game starts: its controllers decide what the d-pad and the stick do. [remaps]: from its .rmp file.
     *  [turbo]: its buttons with turbo on, as turboChanged() gave them. */
    void setGame(const lemuroid::catalog::GameSystem* system, const lemuroid::catalog::SystemCoreConfig* config,
                 lemuroid::input::Remaps remaps = {}, const std::string& turbo = {});
    /** By port: those the game has now, when they aren't the console's first ones. */
    void setControllers(const std::map<int, const lemuroid::catalog::ControllerConfig*>& types);
    /** An FBNeo game with three punches and three kicks. It says it once it has started. */
    void usePunchesAndKicks() { keySet = KeySet::ArcadeSix; }

    /** The app's shortcut that a gamepad's button does in [event], and whether it was pressed or let go. */
    std::optional<std::pair<Action, bool>> shortcut(const SDL_Event& event);

    /** From now on pressed() looks for a button of this kind of gamepad. */
    void listen(const std::string& id);
    /** The code of the button or axis pressed in [event], if it's what listen() waits for. */
    std::optional<int> pressed(const SDL_Event& event);

    /** Takes [event] if it's for the game. The mouse's place goes from 0 to 1 across the window. */
    void handle(const SDL_Event& event);
    /** Whose the keys are, in a key event's [which]: the keyboard's that is this player's. 0: the main one's. */
    static constexpr SDL_KeyboardID keyboardOf(int player) { return SDL_KeyboardID(player + 1); }
    /** Which gamepad (Gamepad::key) had a button pressed in [event]; else nothing. */
    std::string used(const SDL_Event& event);

    /** A gamepad that some player has. */
    bool hasGamepad() const;
    /** Whether [event] is a key that the game has a use for, or a gamepad's button. */
    bool plays(const SDL_Event& event);

    // Of the touch controls (see TouchControls), for player 1: what doesn't go straight to the game.
    /** Those that turbo looks at: with it on; [held]: and every one while turbo is held. */
    uint32_t turboButtons(bool held = true) const;
    void touchButton(int button, bool pressed);
    void touchTurbo(bool held) { touched.turbo = held; }
    /** The number keypad's keys, as they are whatever the game's remaps. */
    void keypadButton(int button, bool pressed);
    void keypadStick(bool left, float x, float y) { (left ? touched.left : touched.right) = {x, y}; }

    /** Sends what changed to the engine; call before each frame. */
    void send();

    /** What to keep of the game's turbo buttons, when a player has just changed them. */
    std::optional<std::string> turboChanged();
    /** The buttons with turbo on, as the console calls them, a line for each player; empty: none. */
    std::string turboSign() const;
    /** Something to tell the user, once. */
    Notice takeMessage() { return std::exchange(message, {}); }

    /** Lets everything go (pause). */
    void releaseAll();
    /** Lets the keyboard and the mouse go: they were taken to another window. */
    void releaseKeys();

    void rumble(int player, float weak, float strong);

    /** The game reads the whole keyboard (DOS). */
    bool usesKeyboard() const { return keyboardGame; }

private:
    struct Stick {
        float x = 0, y = 0;
    };
    struct Pad {
        SDL_Gamepad* gamepad = nullptr;
        std::string id, key;
        int number = 1, player = NOBODY;
        /** Buttons held, by SDL's number. */
        uint64_t held = 0;
        /** Axes pushed past half way, by axisCode() - FIRST_AXIS_CODE. */
        uint32_t axes = 0;
    };
    struct Sent {
        uint32_t buttons = 0;
        Stick dpad, left, right;
    };

    void onKey(const SDL_KeyboardEvent& key);
    void onMouse(float x, float y, bool pressed);
    void addGamepad(SDL_JoystickID id);
    Pad* padOf(SDL_JoystickID id);
    const Bindings& bindingsOf(const Pad& pad) const;
    /** 0 to 1: how far the keys or buttons of [action] are pressed. */
    float amount(const Pad& pad, Action action) const;
    float amountOfKeys(int player, Action action) const;
    /** Of the user's choice, or the first that is free. */
    void givePlayers();
    uint32_t remapped(int player, uint32_t buttons) const;
    /** What's on the console's [button]. */
    QString signOf(int player, int button) const;
    /** The buttons with turbo on, pressed and let go again and again. */
    uint32_t withTurbo(int player, uint32_t buttons);
    /** The axis code that has just gone past half way, or come back. */
    std::optional<std::pair<int, bool>> crossed(Pad& pad, const SDL_GamepadAxisEvent& event);
    /** Looks at where the axes are: they may have moved while nobody took their events. */
    void lookAtAxes();
    void sendMotion(int player, unsigned source, Stick value, Stick& sent);
    void releaseTouch();

    struct Touched {
        /** Held; and pressed since the last frame, even if they were let go. */
        uint32_t held = 0, tapped = 0, keypad = 0, keypadTapped = 0;
        bool turbo = false;
        Stick left, right;
    };

    struct Keys {
        /** Held; and pressed since the last frame, even if they were let go. */
        std::bitset<SDL_SCANCODE_COUNT> held, tapped;
    };

    /** More than the players: some may be nobody's, or two the same player's. */
    std::array<Pad, 8> pads;
    std::array<Sent, PLAYERS> sent;
    std::array<const lemuroid::catalog::ControllerConfig*, PLAYERS> controllers {};
    /** Of the gamepads, pressed since the last frame: a press shorter than a frame still reaches the game. */
    std::array<uint32_t, PLAYERS> tapped {};
    Touched touched;
    ControlsConfig config;
    lemuroid::input::Remaps remaps;
    lemuroid::input::Turbo turbo;
    struct Repeats {
        /** Held; held and sent as they are; held and repeating. */
        uint32_t held = 0, plain = 0, repeating = 0;
        std::array<std::chrono::steady_clock::time_point, RETROPAD_BUTTONS> since;
    };
    std::array<Repeats, PLAYERS> repeats;
    Notice message;
    /** Since then, a gamepad that comes is one that was just plugged in. */
    std::chrono::steady_clock::time_point settled;
    void tellGamepad(const Pad& pad, bool came);
    /** The kind of gamepad listen() waits for. */
    std::string listened;
    /** The main keyboard's, and those of each player's own. */
    std::array<Keys, 1 + PLAYERS> keyboards;
    bool keyboardGame = false;
    KeySet keySet = KeySet::Common;
    bool mame = false;
    bool touching = false;
    /** Held in a DOS game, with what each was when pressed: Shift may change it before it's let go. */
    std::vector<std::pair<SDL_Scancode, SDL_Keycode>> gameKeys;
};

/** Gamepad::style of one that SDL doesn't know, by what it's called. */
std::string styleFromName(const std::string& name);

/** Adds the gamepads that SDL doesn't know by itself; [lines]: as in gamecontrollerdb.txt. How many; less than 0: it failed. */
int addKnownGamepads(const std::string& lines);

} // namespace app
