// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <SDL3/SDL.h>

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "catalog/catalog.h"

namespace app {

/**
 * Keyboard, gamepads and mouse to the game's controllers. Up to four gamepads, player 1 first; the
 * keyboard is player 1's too. The keys are RetroArch's: arrows, Z X A S, Q W, Enter and right Shift.
 */
class Controls {
public:
    static constexpr int PLAYERS = 4;

    ~Controls();

    /** A game starts: its controllers decide what the d-pad and the stick do. */
    void setGame(const lemuroid::catalog::GameSystem* system, const lemuroid::catalog::SystemCoreConfig* config);

    /** Takes [event] if it's for the game. [picture]: where the window's points are, for the mouse. */
    void handle(const SDL_Event& event, SDL_Window* window);

    /** Sends what changed to the engine; call before each frame. */
    void send();

    /** Lets everything go (pause, lost focus). */
    void releaseAll();

    void rumble(int player, float weak, float strong);

    /** The game reads the whole keyboard (DOS). */
    bool usesKeyboard() const { return keyboardGame; }

private:
    struct Stick {
        float x = 0, y = 0;
    };
    struct Pad {
        SDL_Gamepad* gamepad = nullptr;
        uint32_t held = 0;
    };
    struct Sent {
        uint32_t buttons = 0;
        Stick dpad, left, right;
    };

    void onKey(const SDL_KeyboardEvent& key);
    void onMouse(float x, float y, bool pressed, SDL_Window* window);
    void addGamepad(SDL_JoystickID id);
    void sendMotion(int player, unsigned source, Stick value, Stick& sent);
    void releaseTouch();

    std::array<Pad, PLAYERS> pads;
    std::array<Sent, PLAYERS> sent;
    std::array<const lemuroid::catalog::ControllerConfig*, PLAYERS> controllers {};
    /** Pressed since the last frame: a press shorter than a frame still reaches the game. */
    std::array<uint32_t, PLAYERS> tapped {};
    uint32_t keys = 0;
    /** Keyboard as sticks: left, right, up, down of the left stick, then of the right one. */
    uint32_t stickKeys = 0;
    bool keyboardGame = false;
    bool arrowsAreStick = false;
    bool touching = false;
    std::vector<SDL_Keycode> gameKeys;
};

} // namespace app
