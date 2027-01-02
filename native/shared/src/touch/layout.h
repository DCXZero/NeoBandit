// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit: the touch controls of every system: which buttons there are and where they go.
// The round layout (a dial with buttons around it) follows Lemuroid's and PadKit's
// (Swordfish90, Apache 2.0), which this replaces. Sizes: android/modules/lemuroid-touchinput/SIZING.md.

#ifndef LEMUROID_SHARED_TOUCH_LAYOUT_H
#define LEMUROID_SHARED_TOUCH_LAYOUT_H

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "touchsettings.h"

namespace lemuroid::touch {

/**
 * Buttons are numbered 0 to 31, so any set of them is one 32-bit mask: the game's buttons are
 * libretro's (RETRO_DEVICE_ID_JOYPAD_*, 0 to 15), then the app's own, then the number keypad's keys.
 */
namespace button {
inline constexpr int B = 0, Y = 1, SELECT = 2, START = 3, UP = 4, DOWN = 5, LEFT = 6, RIGHT = 7;
inline constexpr int A = 8, X = 9, L1 = 10, R1 = 11, L2 = 12, R2 = 13, L3 = 14, R3 = 15;
inline constexpr int FAST_FORWARD = 16, TURBO = 17, KEYPAD = 18, MENU = 19;
inline constexpr int KEYPAD_FIRST = 20, KEYPAD_KEYS = 12;
inline constexpr int COUNT = 32;

inline constexpr uint32_t mask(int id) { return uint32_t{1} << id; }
inline constexpr uint32_t PAD_MASK = 0xFFFF;
inline constexpr uint32_t DPAD_MASK = mask(UP) | mask(DOWN) | mask(LEFT) | mask(RIGHT);
} // namespace button

/** What a d-pad or a stick moves. */
enum class Direction { Dpad = 0, LeftStick = 1, RightStick = 2, DpadAndLeftStick = 3 };

/** Pictures on buttons; each platform draws them its own way. */
enum class Icon {
    None = 0, Up, Down, Left, Right, AltUp, AltDown, AltLeft, AltRight,
    Start, Select, Coin, Menu, FastForward, Turbo, Keypad, Keyboard, Microphone, CloseScreen,
    Cross, Circle, Square, Triangle,
};

struct Point {
    float x = 0, y = 0;
    bool operator==(const Point&) const = default;
};

struct Rect {
    float left = 0, top = 0, right = 0, bottom = 0;

    float width() const { return right - left; }
    float height() const { return bottom - top; }
    float centerX() const { return (left + right) / 2; }
    float centerY() const { return (top + bottom) / 2; }
    bool operator==(const Rect&) const = default;
};

/** One place to press inside a control: a button, a d-pad direction, or a spot that presses two buttons. */
struct Spot {
    /** The buttons it presses. */
    uint32_t buttons = 0;
    /** Its middle, from the control's middle, and its radius, in control radiuses, for touches. */
    Point anchor;
    float radius = 0;
    /** Where it's drawn, in pixels. */
    Rect rect;
    Icon icon = Icon::None;
    std::string label;
    /** Presses both of its neighbours. */
    bool composite = false;
};

struct Control {
    enum class Kind { Buttons, Cross, Stick };

    /** The same control keeps its key when the layout is worked out again (a finger on it stays on it). */
    int key = 0;
    Kind kind = Kind::Buttons;
    /** Its circle's square, in pixels. */
    Rect rect;
    /** The buttons; a d-pad's directions: right, down, left, up, then the diagonals between them. */
    std::vector<Spot> spots;
    /** D-pads and sticks. */
    Direction direction = Direction::Dpad;
    bool diagonals = true;
    /** The button a double tap on the stick holds. */
    uint32_t stickButton = 0;
    /** Fingers slide between these controls without lifting (face and shoulder buttons). */
    bool slides = false;
    /** A touch just outside presses it (not for Menu and the like: a slip would open the menu). */
    bool nearMisses = false;
    /** Six buttons: each row has its own background, from the first to the last of its three buttons. */
    bool rows = false;
};

/** The game screen and what's on it. */
struct Screen {
    /** In pixels; [density]: pixels per dp. */
    float width = 0, height = 0, density = 1;
    /** The camera cutout's height at the top, in pixels: the game picture stays under it. */
    float topInset = 0;
    bool landscape = false;
    /** Without the controls (a gamepad is connected) the game takes the whole screen. */
    bool controlsVisible = true;
    /** In landscape: the controls go over the game (else beside it: DS and 3DS). */
    bool overGame = true;
    /** In landscape beside the game: the most of the width each side takes; 0: no limit. */
    float sideMaxFraction = 0;
    /** The game picture's width / height; 0: not known yet. */
    float aspectRatio = 0;
    Settings settings;
    bool fastForwardButton = false, turboButton = false, keypadButton = false;
    /** The number keypad's 12 labels while it's shown, else empty. */
    std::vector<std::string> keypad;
    /** The game's button remaps (what each button sends, -1: nothing), for buttons named after them. */
    std::array<int8_t, 16> remaps = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
};

struct Layout {
    /** Where the game picture goes. */
    Rect viewport;
    /** Darker areas behind the controls, where they aren't over the game. */
    std::vector<Rect> panels;
    std::vector<Control> controls;
    /** The keypad's background, when shown. */
    std::optional<Rect> keypad;
    /** The game itself has a touchscreen (DS, 3DS): touches beside the buttons are meant for it. */
    bool touchscreen = false;
};

/** Every controller's name, as in ControllerConfig (TouchControllerID on Android). */
const std::vector<std::string>& controllerNames();

/** A button as the console calls it: its libretro number, and what's written or drawn on it. */
struct ButtonName {
    int id = 0;
    std::string label;
    Icon icon = Icon::None;
};

/** What a console's controller has, for a list: the face buttons, the shoulders, then Select and Start. */
struct ControllerButtons {
    std::vector<ButtonName> buttons;
    bool leftStick = false, rightStick = false;
    /** The right stick is the Nintendo 64's C buttons. */
    bool cButtons = false;
};

/** Of [controller]; empty if the name isn't known. */
ControllerButtons buttonsOf(const std::string& controller);

/** How a message calls button [id]: what's written on it, or PlayStation's symbol. Empty: the console doesn't have it. */
std::string signOf(const std::string& controller, int id);

/** The controls of [controller] on [screen]; without controls if the name isn't known. */
Layout layOut(const std::string& controller, const Screen& screen);

} // namespace lemuroid::touch

#endif //LEMUROID_SHARED_TOUCH_LAYOUT_H
