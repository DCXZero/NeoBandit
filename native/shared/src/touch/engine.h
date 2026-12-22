// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: turns fingers into buttons, d-pads and sticks.
// Ideas from RetroArch's touch overlay (GPL-3.0: fingers that slide between buttons, touch areas
// that hold on, near misses) and PadKit (Apache 2.0: which part of a control a finger is on).

#ifndef LEMUROID_SHARED_TOUCH_ENGINE_H
#define LEMUROID_SHARED_TOUCH_ENGINE_H

#include <array>
#include <cstdint>

#include "layout.h"

namespace lemuroid::touch {

/** Motion from the tilt sensor, played on the controls. */
struct Tilt {
    uint32_t buttons = 0;
    bool dpad = false;
    /** Which stick follows the tilt: 1 left, 2 right, 0 none. */
    int stick = 0;
    /** -1..1, y up. */
    float x = 0, y = 0;
};

/**
 * Fingers in, pressed buttons out. Every call works out the whole state again from the fingers on
 * screen, so a lost event can't leave a button pressed for longer than its finger. No allocation
 * while playing. Not thread-safe: the owner calls it from one thread.
 */
class Engine {
public:
    /** What a call changed. */
    struct Changes {
        /** Buttons for the app: its own, and the game's buttons it asked for (see [setAppButtons]). */
        uint32_t appPressed = 0, appReleased = 0;
        /** The game's input changed: see [pad]. */
        bool pad = false;
        /** Something is drawn differently. */
        bool look = false;
        /** Vibrate for something pressed, or something let go. */
        bool pressFeedback = false, releaseFeedback = false;
    };

    /** What the game gets. Sticks: -1..1, y down (libretro's way). */
    struct Pad {
        uint32_t buttons = 0;
        float leftX = 0, leftY = 0, rightX = 0, rightY = 0;
        bool operator==(const Pad&) const = default;
    };

    /** How a control is drawn right now. */
    struct Look {
        uint32_t pressed = 0;
        /** Sticks: -1..1, y up. */
        Point stick;
        bool operator==(const Look&) const = default;
    };

    /**
     * Fingers stay on the controls they hold, when the new layout still has them. [density]: pixels
     * per dp.
     */
    Changes setLayout(Layout layout, float density);
    const Layout& layout() const { return layout_; }

    /** What each of the game's buttons sends instead (-1: nothing). */
    Changes setRemaps(const std::array<int8_t, 16>& remaps);
    /** The game's buttons the app handles itself (turbo): they're only reported in [Changes]. */
    void setAppButtons(uint32_t buttons) { appButtons_ = buttons; }
    Changes setTilt(const Tilt& tilt);

    /** [finger]: 0 to 31, the same until it's lifted. [time] in milliseconds. */
    Changes down(int finger, float x, float y, int64_t time);
    Changes move(int finger, float x, float y);
    Changes up(int finger);
    /** Every finger is gone (the system took the gesture, or the game is paused). */
    Changes cancel();

    const Pad& pad() const { return pad_; }
    const Look& look(size_t control) const { return looks_[control]; }
    /** The finger that isn't on a control, in pixels, for games with a touchscreen; false if none. */
    bool screenTouch(Point& out) const;

    static constexpr int MAX_FINGERS = 32;
    /** Two taps on a stick within this press its button. */
    static constexpr int64_t DOUBLE_TAP_MILLIS = 200;

private:
    struct Finger {
        bool down = false;
        /** Index in the layout; NONE, or SCREEN: it touches the game. */
        int control = -1;
        int spot = -1;
        /** Which came last, when two are on the same d-pad or stick. */
        uint32_t order = 0;
        float x = 0, y = 0;
        /** Sticks: where it went down. */
        float startX = 0, startY = 0;
        bool stickPressed = false;
    };
    static constexpr int NONE = -1, SCREEN = -2;
    /** The most controls a layout has: two dials, five around each, six function buttons, a keypad. */
    static constexpr size_t MAX_CONTROLS = 40;

    int controlAt(float x, float y, bool slidingOnly) const;
    int nearestControl(float x, float y) const;
    void track(Finger& finger);
    int spotAt(const Control& control, const Finger& finger) const;
    int directionAt(const Control& control, const Finger& finger) const;
    Changes update();

    Layout layout_;
    std::array<Finger, MAX_FINGERS> fingers_;
    std::array<Look, MAX_CONTROLS> looks_;
    std::array<int8_t, 16> remaps_ = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
    Tilt tilt_;
    uint32_t appButtons_ = 0;
    /** Held buttons, and those of them that went to the app when pressed. */
    uint32_t held_ = 0, heldByApp_ = 0;
    /** Those of them only the tilt holds. */
    uint32_t tiltHeld_ = 0;
    uint32_t touchedDirections_ = 0;
    int touchedSticks_ = 0;
    Pad pad_;
    uint32_t order_ = 0;
    int lastStickKey_ = -1;
    int64_t lastStickTime_ = 0;
    float density_ = 1;
};

} // namespace lemuroid::touch

#endif //LEMUROID_SHARED_TOUCH_ENGINE_H
