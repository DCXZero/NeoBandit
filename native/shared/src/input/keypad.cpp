// SPDX-License-Identifier: GPL-3.0-or-later

#include "keypad.h"

#include <algorithm>
#include <cmath>

namespace lemuroid::input {

namespace {

// RetroPad ids.
constexpr int Y = 1, SELECT = 2, START = 3, X = 9, L = 10, R = 11, L2 = 12, R2 = 13, L3 = 14, R3 = 15;

KeypadKey button(const char* label, int id) {
    return {.label = label, .kind = KeypadKey::Kind::Button, .code = id};
}

KeypadKey stick(const char* label, int source, float x, float y) {
    return {.label = label, .kind = KeypadKey::Kind::Stick, .code = source, .x = x, .y = y};
}

KeypadKey keyboard(const char* label, char key) {
    return {.label = label, .kind = KeypadKey::Kind::Keyboard, .code = key};
}

} // namespace

std::vector<KeypadKey> keypadFor(const std::string& coreId) {
    if (coreId == "GEARCOLECO") {
        // The RetroPad buttons, plus the left stick for 9 (up or down) and 0 (left or right).
        return {
                button("1", Y), button("2", X), button("3", L),
                button("4", R), button("5", L2), button("6", R2),
                button("7", L3), button("8", R3), stick("9", STICK_LEFT, 0, 1),
                button("*", START), stick("0", STICK_LEFT, 1, 0), button("#", SELECT),
        };
    }
    if (coreId == "FREEINTV") {
        // Its keyboard: the keys 0-9, [ (Clear) and ] (Enter).
        return {
                keyboard("1", '1'), keyboard("2", '2'), keyboard("3", '3'),
                keyboard("4", '4'), keyboard("5", '5'), keyboard("6", '6'),
                keyboard("7", '7'), keyboard("8", '8'), keyboard("9", '9'),
                keyboard("CLR", '['), keyboard("0", '0'), keyboard("ENT", ']'),
        };
    }
    if (coreId == "A5200") {
        // The right stick is a keypad around 5 (pushed towards a key presses it), and the RetroPad
        // buttons do 0, 5, * and #.
        const float d = 1.0f / std::sqrt(2.0f);
        return {
                stick("1", STICK_RIGHT, -d, -d), stick("2", STICK_RIGHT, 0, -1), stick("3", STICK_RIGHT, d, -d),
                stick("4", STICK_RIGHT, -1, 0), button("5", R3), stick("6", STICK_RIGHT, 1, 0),
                stick("7", STICK_RIGHT, -d, d), stick("8", STICK_RIGHT, 0, 1), stick("9", STICK_RIGHT, d, d),
                button("*", Y), button("0", R), button("#", X),
        };
    }
    return {};
}

std::pair<float, float> KeypadSticks::onKey(const std::vector<KeypadKey>& keys, int index, bool pressed) {
    if (index < 0 || static_cast<size_t>(index) >= keys.size()) return {0, 0};
    auto& held = held_[keys[index].code];
    held.erase(std::remove(held.begin(), held.end(), index), held.end());
    if (pressed) held.push_back(index);
    if (held.empty()) return {0, 0};
    const auto& last = keys[held.back()];
    return {last.x, last.y};
}

} // namespace lemuroid::input
