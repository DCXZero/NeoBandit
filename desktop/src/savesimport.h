// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QString>

#include <vector>

#include "datafolder.h"
#include "library.h"

namespace app {

struct ImportResult {
    int saves = 0, states = 0;
    /** In a format that can't be used, or older copies of one that was imported. */
    int skipped = 0;
    /** Of no console that could be told. */
    int unknown = 0;
    bool failed = false;
};

/**
 * Copies the saves and states of another emulator (its folder, or a zip) into the app's folder, with
 * the names of the games in the library. What they replace is kept next to them, as "<name>.backup1".
 * Slow: on its own thread, with no game running. [games]: the library's.
 */
ImportResult importSaves(const QString& source, const DataFolder& data, const Library& library, const std::vector<Game>& games);

} // namespace app
