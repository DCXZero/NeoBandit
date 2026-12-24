// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <array>

#include "translate.h"

namespace app {

/** What the library shows of each game: what's stored, its name, and its folder here and on libretro's server. */
struct Artwork {
    const char *id, *name, *folder, *onlineFolder;
};

inline const std::array<Artwork, 3>& artworks() {
    static const std::array<Artwork, 3> all = {{
        {"boxart", later("Game cover"), "boxarts", "Named_Boxarts"},
        {"snap", later("In-game screenshot"), "screenshots", "Named_Snaps"},
        {"title", later("Title screen"), "titles", "Named_Titles"},
    }};
    return all;
}

} // namespace app
