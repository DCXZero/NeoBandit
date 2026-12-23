// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <string_view>

namespace app {

/**
 * What the DS's and 3DS's "Automatic" screens layout is here: on a phone it follows how it's held, and
 * a computer's screen is always wide.
 */
inline std::string_view sideBySide(std::string_view option) { return option == "citra_layout_option" ? "side_by_side" : "left-right"; }

/** The DS's second layout, which its "next layout" button switches to, for each first one: as on Android. */
inline std::string_view otherLayout(std::string_view first) {
    if (first == "top-bottom") return "left-right";
    if (first == "largescreen-top") return "largescreen-bottom";
    if (first == "top") return "bottom";
    return "top-bottom";
}

} // namespace app
