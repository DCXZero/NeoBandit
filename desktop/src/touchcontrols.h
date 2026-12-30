// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "gamefile.h"
#include "graphics/graphics.h"
#include "input/keypad.h"
#include "input/remaps.h"
#include "touch/engine.h"
#include "touch/skin.h"
#include "touch/touchsettings.h"

namespace app {

class Controls;

/** The user's choices for the touch controls. Defaults as on Android. */
struct TouchSettings {
    /** Shown when the screen is touched. */
    bool enabled = true;
    bool fastForwardButton = true, turboButton = true;
    /** Sizes and places, by touch::preferenceKey(); those that aren't here are as they came. */
    std::map<std::string, lemuroid::touch::Settings> places;

    bool operator==(const TouchSettings&) const = default;
};

/** A finger on the game, or the mouse as one. */
struct TouchPoint {
    static constexpr int64_t MOUSE = -1;
    enum class Does { Down, Move, Up };

    /** The same until it's lifted. */
    int64_t id = 0;
    Does does = Does::Down;
    /** From 0 to 1 across the window. */
    float x = 0, y = 0;
};

/**
 * The buttons over the game for touch screens: they come when the screen is touched, and go when a key or a
 * gamepad is used. Where they are and what fingers do is in native/shared/src/touch. For the player's thread.
 */
class TouchControls {
public:
    using Clock = std::chrono::steady_clock;

    explicit TouchControls(Controls& controls) : controls(controls) { fingers.fill(FREE); }

    /** What the app does when one of its buttons is pressed. */
    struct Wants {
        bool menu = false, fastForward = false;
    };

    /** A game starts, or null: ended. [touched]: it was started by touch. */
    void setGame(const GameFile* game, const lemuroid::input::Remaps& remaps = {}, bool touched = false);
    /** The one that the first player has now. */
    void setController(const lemuroid::catalog::ControllerConfig* now);
    void setSettings(const TouchSettings& settings);
    /** [density]: the screen's pixels for one of Android's "dp" (1/160 of an inch). */
    void resize(int width, int height, float density);

    /** [milliseconds]: when, on any clock. */
    void touch(const TouchPoint& point, int64_t milliseconds, bool paused);
    /** A key or a gamepad's button was used in the game. */
    void otherUsed(bool keyboard);
    /** To change their place, whether or not the screen was touched. */
    void show();
    /** Every finger is gone: the game is paused, or another window took them. */
    void releaseAll();

    /** Before each frame. */
    void update(Clock::time_point now);
    /** What was asked for since the last time. */
    Wants takeWants() { return std::exchange(wants, {}); }

    bool shown() const { return visible; }
    /** The game's bottom left corner, from that of the window, in pixels. None when the controls are over it. */
    std::optional<std::pair<int, int>> gameCorner() const { return visible ? corner : std::pair(0, 0); }
    /** Its button is there, and lights up while it's on. */
    bool showsFastForward() const { return visible && fastForwards && settings.fastForwardButton; }
    void draw(libretrodroid::Graphics& graphics, bool fastForward);
    /** Before the graphics they were drawn with are gone. */
    void forget();

private:
    using Shape = lemuroid::touch::Shape;

    void hide();
    void lay();
    /** Tells the game and the app what [changes] changed. */
    void apply(const lemuroid::touch::Engine::Changes& changes);
    void appButton(int button, bool pressed, bool& layAgain);
    void sendScreen(float x, float y);
    void releaseScreen();
    int fingerOf(int64_t id, bool make);
    const libretrodroid::Picture* pictureOf(libretrodroid::Graphics& graphics, const Shape& shape);

    Controls& controls;
    TouchSettings settings;
    const lemuroid::catalog::ControllerConfig* controller = nullptr;
    /** The game has a touch screen of its own; it has fast-forward. */
    bool touchGame = false, fastForwards = false;
    std::vector<lemuroid::input::KeypadKey> keypad;
    lemuroid::input::KeypadSticks keypadSticks;
    std::array<int8_t, 16> remaps {};
    int width = 0, height = 0;
    float density = 1, aspectRatio = 0, opacity = 1;

    bool visible = false, keypadShown = false;
    std::optional<std::pair<int, int>> corner = std::pair(0, 0);
    /** The keyboard plays a game with a touch screen: fingers are for that one. */
    bool keysUsed = false;
    lemuroid::touch::Engine engine;
    /** Which finger each of the engine's is; FREE: none. */
    static constexpr int64_t FREE = INT64_MIN;
    std::array<int64_t, lemuroid::touch::Engine::MAX_FINGERS> fingers {};
    /** The one on the game's own touch screen while the controls are hidden. */
    int64_t screenFinger = FREE;
    bool screenTouched = false;
    /** The menu's button is held since then. */
    std::optional<Clock::time_point> menuSince;
    Wants wants;

    /** What is drawn, back to front, for the look they were made for. */
    bool changed = true;
    lemuroid::touch::Highlights lights;
    std::vector<Shape> shapes;
    std::vector<std::string> labels;
    using Key = std::tuple<int, int, int, int, int, uint32_t, int>;
    std::map<Key, std::unique_ptr<libretrodroid::Picture>> pictures;
};

} // namespace app
