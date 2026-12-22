// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "controls.h"

#include <algorithm>
#include <cmath>

#include "input.h"
#include "libretro.h"
#include "libretrodroid.h"
#include "platform_sdl.h"

using libretrodroid::Input;
using libretrodroid::LibretroDroid;

namespace app {

namespace {

constexpr uint32_t bit(unsigned button) { return 1u << button; }

constexpr float DEAD_ZONE = 0.15f;
constexpr float PRESSED = 0.5f;

/** By place, as on the original controllers (B is the bottom button, A the right one). */
std::optional<unsigned> buttonOf(int gamepadButton) {
    switch (gamepadButton) {
        case SDL_GAMEPAD_BUTTON_SOUTH: return RETRO_DEVICE_ID_JOYPAD_B;
        case SDL_GAMEPAD_BUTTON_EAST: return RETRO_DEVICE_ID_JOYPAD_A;
        case SDL_GAMEPAD_BUTTON_WEST: return RETRO_DEVICE_ID_JOYPAD_Y;
        case SDL_GAMEPAD_BUTTON_NORTH: return RETRO_DEVICE_ID_JOYPAD_X;
        case SDL_GAMEPAD_BUTTON_BACK: return RETRO_DEVICE_ID_JOYPAD_SELECT;
        case SDL_GAMEPAD_BUTTON_START: return RETRO_DEVICE_ID_JOYPAD_START;
        case SDL_GAMEPAD_BUTTON_LEFT_STICK: return RETRO_DEVICE_ID_JOYPAD_L3;
        case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return RETRO_DEVICE_ID_JOYPAD_R3;
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return RETRO_DEVICE_ID_JOYPAD_L;
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return RETRO_DEVICE_ID_JOYPAD_R;
        case SDL_GAMEPAD_BUTTON_DPAD_UP: return RETRO_DEVICE_ID_JOYPAD_UP;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return RETRO_DEVICE_ID_JOYPAD_DOWN;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return RETRO_DEVICE_ID_JOYPAD_LEFT;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return RETRO_DEVICE_ID_JOYPAD_RIGHT;
        default: return std::nullopt;
    }
}

/** By place on the keyboard, so other layouts (AZERTY) keep the shape. */
std::optional<unsigned> buttonOf(SDL_Scancode key) {
    switch (key) {
        case SDL_SCANCODE_Z: return RETRO_DEVICE_ID_JOYPAD_B;
        case SDL_SCANCODE_X: return RETRO_DEVICE_ID_JOYPAD_A;
        case SDL_SCANCODE_A: return RETRO_DEVICE_ID_JOYPAD_Y;
        case SDL_SCANCODE_S: return RETRO_DEVICE_ID_JOYPAD_X;
        case SDL_SCANCODE_Q: return RETRO_DEVICE_ID_JOYPAD_L;
        case SDL_SCANCODE_W: return RETRO_DEVICE_ID_JOYPAD_R;
        case SDL_SCANCODE_1: return RETRO_DEVICE_ID_JOYPAD_L2;
        case SDL_SCANCODE_2: return RETRO_DEVICE_ID_JOYPAD_R2;
        case SDL_SCANCODE_3: return RETRO_DEVICE_ID_JOYPAD_L3;
        case SDL_SCANCODE_4: return RETRO_DEVICE_ID_JOYPAD_R3;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return RETRO_DEVICE_ID_JOYPAD_START;
        case SDL_SCANCODE_RSHIFT: case SDL_SCANCODE_BACKSPACE: return RETRO_DEVICE_ID_JOYPAD_SELECT;
        default: return std::nullopt;
    }
}

/** 0-3: left, right, up, down of a cross of four keys. */
std::optional<int> directionOf(SDL_Scancode key, const std::array<SDL_Scancode, 4>& cross) {
    const auto found = std::find(cross.begin(), cross.end(), key);
    if (found == cross.end()) return std::nullopt;
    return int(found - cross.begin());
}

constexpr std::array ARROWS = {SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN};
constexpr std::array IJKL = {SDL_SCANCODE_J, SDL_SCANCODE_L, SDL_SCANCODE_I, SDL_SCANCODE_K};
constexpr std::array NUMPAD = {SDL_SCANCODE_KP_4, SDL_SCANCODE_KP_6, SDL_SCANCODE_KP_8, SDL_SCANCODE_KP_2};
constexpr std::array DPAD_BUTTONS = {
    RETRO_DEVICE_ID_JOYPAD_LEFT, RETRO_DEVICE_ID_JOYPAD_RIGHT, RETRO_DEVICE_ID_JOYPAD_UP, RETRO_DEVICE_ID_JOYPAD_DOWN
};

/** SDL's keys are libretro's for the characters; the others need this. */
unsigned retroKey(SDL_Keycode key) {
    if (key < 128) return unsigned(key);
    if (key >= SDLK_F1 && key <= SDLK_F12) return RETROK_F1 + unsigned(key - SDLK_F1);
    if (key >= SDLK_KP_1 && key <= SDLK_KP_9) return RETROK_KP1 + unsigned(key - SDLK_KP_1);
    switch (key) {
        case SDLK_KP_0: return RETROK_KP0;
        case SDLK_KP_PERIOD: return RETROK_KP_PERIOD;
        case SDLK_KP_DIVIDE: return RETROK_KP_DIVIDE;
        case SDLK_KP_MULTIPLY: return RETROK_KP_MULTIPLY;
        case SDLK_KP_MINUS: return RETROK_KP_MINUS;
        case SDLK_KP_PLUS: return RETROK_KP_PLUS;
        case SDLK_KP_ENTER: return RETROK_KP_ENTER;
        case SDLK_UP: return RETROK_UP;
        case SDLK_DOWN: return RETROK_DOWN;
        case SDLK_LEFT: return RETROK_LEFT;
        case SDLK_RIGHT: return RETROK_RIGHT;
        case SDLK_INSERT: return RETROK_INSERT;
        case SDLK_HOME: return RETROK_HOME;
        case SDLK_END: return RETROK_END;
        case SDLK_PAGEUP: return RETROK_PAGEUP;
        case SDLK_PAGEDOWN: return RETROK_PAGEDOWN;
        case SDLK_NUMLOCKCLEAR: return RETROK_NUMLOCK;
        case SDLK_CAPSLOCK: return RETROK_CAPSLOCK;
        case SDLK_SCROLLLOCK: return RETROK_SCROLLOCK;
        case SDLK_LSHIFT: return RETROK_LSHIFT;
        case SDLK_RSHIFT: return RETROK_RSHIFT;
        case SDLK_LCTRL: return RETROK_LCTRL;
        case SDLK_RCTRL: return RETROK_RCTRL;
        case SDLK_LALT: return RETROK_LALT;
        case SDLK_RALT: return RETROK_RALT;
        case SDLK_PRINTSCREEN: return RETROK_PRINT;
        case SDLK_PAUSE: return RETROK_PAUSE;
        default: return RETROK_UNKNOWN;
    }
}

} // namespace

Controls::~Controls() {
    for (auto& pad : pads) if (pad.gamepad != nullptr) SDL_CloseGamepad(pad.gamepad);
}

void Controls::setGame(const lemuroid::catalog::GameSystem* system, const lemuroid::catalog::SystemCoreConfig* config) {
    releaseAll();
    sent = {};
    controllers = {};
    if (config != nullptr) {
        for (const auto& port : config->controllers) {
            if (port.port >= 0 && port.port < PLAYERS && !port.configs.empty()) controllers[size_t(port.port)] = &port.configs.front();
        }
    }
    keyboardGame = system != nullptr && system->id == "DOS";
    // Their games are played with the stick: the arrows are it, and I J K L the d-pad.
    arrowsAreStick = system != nullptr && (system->id == "N64" || system->id == "DREAMCAST" || system->id == "NINTENDO_3DS");
}

void Controls::addGamepad(SDL_JoystickID id) {
    for (int player = 0; player < PLAYERS; player++) {
        auto& pad = pads[size_t(player)];
        if (pad.gamepad != nullptr) continue;
        pad = { SDL_OpenGamepad(id), 0 };
        if (pad.gamepad != nullptr) {
            const char* name = SDL_GetGamepadName(pad.gamepad);
            logLine("Player " + std::to_string(player + 1) + ": " + (name != nullptr ? name : "gamepad"));
        }
        return;
    }
}

void Controls::onKey(const SDL_KeyboardEvent& key) {
    if (keyboardGame) {
        if (key.repeat) return;
        const auto held = std::find_if(gameKeys.begin(), gameKeys.end(), [&](const auto& one) { return one.first == key.scancode; });
        if (key.down == (held != gameKeys.end())) return;
        const unsigned code = retroKey(key.down ? key.key : held->second);
        if (code == RETROK_UNKNOWN) return;
        if (key.down) gameKeys.emplace_back(key.scancode, key.key);
        else gameKeys.erase(held);
        LibretroDroid::getInstance().onKeyboardEvent(key.down, code, code < 128 ? code : 0);
        return;
    }
    uint32_t button = 0, stick = 0;
    const auto dpad = directionOf(key.scancode, arrowsAreStick ? IJKL : ARROWS);
    const auto left = directionOf(key.scancode, arrowsAreStick ? ARROWS : IJKL);
    const auto right = directionOf(key.scancode, NUMPAD);
    if (dpad) button = bit(DPAD_BUTTONS[size_t(*dpad)]);
    else if (left) stick = bit(unsigned(*left));
    else if (right) stick = bit(unsigned(*right) + 4);
    else if (const auto other = buttonOf(key.scancode)) button = bit(*other);
    if (key.down) {
        keys |= button;
        stickKeys |= stick;
        tapped[0] |= button;
    } else {
        keys &= ~button;
        stickKeys &= ~stick;
    }
}

void Controls::onMouse(float x, float y, bool pressed) {
    if (!pressed) return releaseTouch();
    touching = true;
    LibretroDroid::getInstance().onTouchEvent(x * 2 - 1, y * 2 - 1);
}

void Controls::releaseTouch() {
    if (!touching) return;
    touching = false;
    LibretroDroid::getInstance().onTouchEvent(-10, -10);
}

void Controls::handle(const SDL_Event& event) {
    switch (event.type) {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            onKey(event.key);
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event.button.button == SDL_BUTTON_LEFT) onMouse(event.button.x, event.button.y, event.button.down);
            break;
        case SDL_EVENT_MOUSE_MOTION:
            if (touching) onMouse(event.motion.x, event.motion.y, (event.motion.state & SDL_BUTTON_LMASK) != 0);
            break;
        case SDL_EVENT_GAMEPAD_ADDED:
            addGamepad(event.gdevice.which);
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            for (auto& pad : pads) {
                if (pad.gamepad == nullptr || SDL_GetGamepadID(pad.gamepad) != event.gdevice.which) continue;
                SDL_CloseGamepad(pad.gamepad);
                pad = {};
            }
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
            for (size_t player = 0; player < pads.size(); player++) {
                auto& pad = pads[player];
                if (pad.gamepad == nullptr || SDL_GetGamepadID(pad.gamepad) != event.gbutton.which) continue;
                const auto button = buttonOf(event.gbutton.button);
                if (!button) continue;
                if (event.gbutton.down) {
                    pad.held |= bit(*button);
                    tapped[player] |= bit(*button);
                } else {
                    pad.held &= ~bit(*button);
                }
            }
            break;
        default:
            break;
    }
}

void Controls::sendMotion(int player, unsigned source, Stick value, Stick& last) {
    if (value.x == last.x && value.y == last.y) return;
    last = value;
    LibretroDroid::getInstance().onMotionEvent(unsigned(player), source, value.x, value.y);
}

void Controls::send() {
    auto& engine = LibretroDroid::getInstance();
    for (int player = 0; player < PLAYERS; player++) {
        const auto index = size_t(player);
        auto& pad = pads[index];
        uint32_t buttons = pad.held | tapped[index] | (player == 0 ? keys : 0);
        tapped[index] = 0;
        Stick left, right;
        if (pad.gamepad != nullptr) {
            auto axis = [&](SDL_GamepadAxis which) {
                return std::clamp(float(SDL_GetGamepadAxis(pad.gamepad, which)) / 32767.0f, -1.0f, 1.0f);
            };
            auto stick = [&](SDL_GamepadAxis x, SDL_GamepadAxis y) {
                const Stick value { axis(x), axis(y) };
                return std::hypot(value.x, value.y) < DEAD_ZONE ? Stick {} : value;
            };
            left = stick(SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY);
            right = stick(SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY);
            if (axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > PRESSED) buttons |= bit(RETRO_DEVICE_ID_JOYPAD_L2);
            if (axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > PRESSED) buttons |= bit(RETRO_DEVICE_ID_JOYPAD_R2);
        }
        if (player == 0) {
            auto fromKeys = [&](Stick value, unsigned first) {
                auto on = [&](unsigned key) { return (stickKeys & bit(first + key)) != 0 ? 1.0f : 0.0f; };
                const Stick key { on(1) - on(0), on(3) - on(2) };
                return key.x != 0 || key.y != 0 ? key : value;
            };
            left = fromKeys(left, 0);
            right = fromKeys(right, 4);
        }

        // As on Android: on controllers with a single cross or stick, either of the gamepad's moves it.
        Stick dpad;
        if (const auto* controller = controllers[index]; controller != nullptr && controller->mergeDPADAndLeftStickEvents) {
            if (left.x == 0 && left.y == 0) {
                auto on = [&](unsigned button) { return (buttons & bit(button)) != 0 ? 1.0f : 0.0f; };
                left = { on(RETRO_DEVICE_ID_JOYPAD_RIGHT) - on(RETRO_DEVICE_ID_JOYPAD_LEFT),
                         on(RETRO_DEVICE_ID_JOYPAD_DOWN) - on(RETRO_DEVICE_ID_JOYPAD_UP) };
            } else {
                dpad = left;
            }
            if (controller->mergeIntoDPADOnly) left = {};
        }

        auto& last = sent[index];
        sendMotion(player, Input::MOTION_SOURCE_DPAD, dpad, last.dpad);
        sendMotion(player, Input::MOTION_SOURCE_ANALOG_LEFT, left, last.left);
        sendMotion(player, Input::MOTION_SOURCE_ANALOG_RIGHT, right, last.right);
        for (uint32_t changed = buttons ^ last.buttons; changed != 0; changed &= changed - 1) {
            const auto button = unsigned(SDL_MostSignificantBitIndex32(changed & (~changed + 1)));
            engine.onButton(unsigned(player), int(button), (buttons & bit(button)) != 0);
        }
        last.buttons = buttons;
    }
}

void Controls::releaseKeys() {
    keys = stickKeys = 0;
    auto& engine = LibretroDroid::getInstance();
    for (const auto& [place, key] : gameKeys) engine.onKeyboardEvent(false, retroKey(key), 0);
    gameKeys.clear();
    releaseTouch();
}

void Controls::releaseAll() {
    releaseKeys();
    tapped = {};
    for (auto& pad : pads) {
        pad.held = 0;
        if (pad.gamepad != nullptr) SDL_RumbleGamepad(pad.gamepad, 0, 0, 0);
    }
    // The engine's side is cleared by its pause: start from nothing there too.
    sent = {};
}

void Controls::rumble(int player, float weak, float strong) {
    if (player < 0 || player >= PLAYERS || pads[size_t(player)].gamepad == nullptr) return;
    auto level = [](float value) { return Uint16(std::clamp(value, 0.0f, 1.0f) * 65535.0f); };
    // Until the game says otherwise; the time limit is for a game that never does.
    SDL_RumbleGamepad(pads[size_t(player)].gamepad, level(strong), level(weak), 5000);
}

} // namespace app
