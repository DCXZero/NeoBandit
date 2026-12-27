// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "catalog/catalog.h"
#include "datafolder.h"

/** Which system a game file is for, and the file its core opens. */
namespace app {

struct GameFile {
    const lemuroid::catalog::GameSystem* system = nullptr;
    const lemuroid::catalog::SystemCoreConfig* config = nullptr;
    const lemuroid::catalog::Core* core = nullptr;
    /** What the user opened: its name is the saves' name. */
    std::string fileName;
    /** What the core opens: the file itself, or a copy: taken out of a zip, or with a patch. */
    std::string path;
    /** The name of a patch next to the game that can't be used: the game starts without it. */
    std::string unusablePatch;

    std::string title() const;
};

/** Asks the user which of these systems a game is for; null: none. */
using AskSystem = std::function<const lemuroid::catalog::GameSystem*(
        const std::string& fileName, const std::vector<const lemuroid::catalog::GameSystem*>& systems)>;

/**
 * Finds the game's system: from the folders it's in (named after a system, as in the ROMs folder on
 * Android), its extension, its header, and else by asking. Throws, with a message for the user, if it
 * can't be opened; nothing if the user picked no system. [known]: the system, when the library knows it.
 */
std::optional<GameFile> openGameFile(const std::string& path, const DataFolder& data, const AskSystem& ask,
                                     const lemuroid::catalog::GameSystem* known = nullptr);

/** The core's file: "fceumm_libretro.dll" (Windows) or ".so". */
std::string coreFileName(const lemuroid::catalog::Core& core);

/** Every extension a game can have. */
std::vector<std::string> gameExtensions();

} // namespace app
