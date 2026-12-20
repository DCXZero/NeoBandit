// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: GameViewModelTurbo.kt.

#ifndef LEMUROID_SHARED_TURBO_H
#define LEMUROID_SHARED_TURBO_H

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

/**
 * Turbo. While a player's turbo button is held, pressing a button turns turbo on or off for it. A
 * button with turbo on is pressed and released repeatedly (every TURBO_PRESS_MS, then
 * TURBO_RELEASE_MS) for as long as it's held: the platform runs that timer. The buttons with turbo
 * on are remembered per game (encode/decode). Buttons are RetroPad ids (RETRO_DEVICE_ID_JOYPAD_*).
 */
namespace lemuroid::input {

/** About 10 presses per second: each press lasts a few frames, so every game notices it. */
inline constexpr int TURBO_PRESS_MS = 50;
inline constexpr int TURBO_RELEASE_MS = 50;

/** Action buttons only (B, Y, A, X, L, R, L2, R2): not the d-pad, sticks, Start or Select. */
bool isTurboButton(int button);

class Turbo {
public:
    /** What the platform does with a button event. */
    enum class Action {
        /** Not turbo's: send it to the core. */
        Pass,
        /** Taken care of: nothing reaches the core. */
        Consumed,
        /** Start pressing and releasing the button repeatedly (replacing a repeat already running). */
        StartRepeat,
        /** Stop its repeat and release it. */
        StopRepeat,
    };

    using PortButton = std::pair<int, int>;

    void setTurboHeld(int port, bool held);
    Action onButton(int port, int button, bool pressed);

    /** Stops every repeat and forgets held turbo buttons (the game is being paused). Returns those to release. */
    std::vector<PortButton> releaseAll();

    /**
     * Turbo off for every button (the turbo button was hidden). With [forget], the game's remembered
     * buttons go too; without, they come back with the next restore. Returns the repeats to release.
     */
    std::vector<PortButton> clear(bool forget);

    /** Whether the remembered buttons should be read now (once per session, until a clear without forget). */
    bool beginRestore();
    /** The remembered buttons, read: applied unless a button was toggled meanwhile. */
    void restore(const std::map<int, std::set<int>>& saved);

    /** Whether the buttons changed in a way to remember since the last call (then save encode()). */
    bool takeChanged();

    std::set<int> buttons(int port) const;
    std::string encode() const;

    /** "0:0,8;1:1": player, then buttons. */
    static std::string encode(const std::map<int, std::set<int>>& buttons);
    static std::map<int, std::set<int>> decode(const std::string& value);

private:
    std::set<int> held_;
    std::map<int, std::set<int>> buttons_;
    std::set<PortButton> toggles_;
    std::set<PortButton> repeating_;
    bool restored_ = false;
    bool changed_ = false;
};

} // namespace lemuroid::input

#endif //LEMUROID_SHARED_TURBO_H
