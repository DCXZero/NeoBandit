// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <algorithm>
#include <chrono>
#include <string>

namespace app {

/** A short message over the game, with one of resources/icons (or none). */
struct Notice {
    std::string icon;
    std::string text;
    /** Something went wrong: the icon is red. */
    bool problem = false;

    bool operator==(const Notice&) const = default;
};

/** For how long a message is there, as on Android (GameMessage): long ones take longer to read. */
inline std::chrono::seconds timeToRead(const std::string& text) {
    // Letters, whatever their size.
    const auto letters = std::ranges::count_if(text, [](char each) { return (each & 0xC0) != 0x80; });
    return std::chrono::seconds(letters > 60 || text.find('\n') != std::string::npos ? 6 : 3);
}

} // namespace app
