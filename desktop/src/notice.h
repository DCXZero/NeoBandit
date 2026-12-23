// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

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

} // namespace app
