// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: GameViewModelKeypad.kt.

#ifndef LEMUROID_SHARED_KEYPAD_H
#define LEMUROID_SHARED_KEYPAD_H

#include <map>
#include <string>
#include <utility>
#include <vector>

/**
 * The on-screen number keypad of consoles whose controllers had one (ColecoVision, Intellivision,
 * Atari 5200), and what each key does on the core's inputs. Drawing it is up to each platform.
 */
namespace lemuroid::input {

struct KeypadKey {
    enum class Kind {
        /** A RetroPad button ([code]: RETRO_DEVICE_ID_JOYPAD_*), held while the key is. */
        Button,
        /** A stick ([code]: 0 left, 1 right) pushed to ([x], [y]) while the key is held (y down). */
        Stick,
        /** A key of the core's keyboard ([code]: a libretro key code, its ASCII value here). */
        Keyboard,
    };

    std::string label;
    Kind kind;
    int code;
    float x = 0;
    float y = 0;
};

inline constexpr int STICK_LEFT = 0;
inline constexpr int STICK_RIGHT = 1;

/** The 12 keys, in rows of 3 (1 2 3 / 4 5 6 / 7 8 9 / bottom row); empty: the core has no keypad. */
std::vector<KeypadKey> keypadFor(const std::string& coreId);

/**
 * Where the keypad's stick keys put each stick. A stick points one way at a time: the last key pressed
 * on it wins, and letting it go goes back to a key still held on the same stick (centered when none is).
 */
class KeypadSticks {
public:
    /** Key [index] (of [keys], a Stick key) pressed or released: where its stick points now. */
    std::pair<float, float> onKey(const std::vector<KeypadKey>& keys, int index, bool pressed);

private:
    std::map<int, std::vector<int>> held_;
};

} // namespace lemuroid::input

#endif //LEMUROID_SHARED_KEYPAD_H
