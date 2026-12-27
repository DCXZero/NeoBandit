// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit: the rules for importing saves.
#ifndef LEMUROID_SHARED_IMPORTNAMES_H
#define LEMUROID_SHARED_IMPORTNAMES_H

#include <optional>
#include <string>
#include <vector>

/**
 * Saves from other emulators (RetroArch, Lemuroid, Pizza Boy...): what each file is, which console
 * and game it belongs to, and the name it gets here. Each platform finds and copies the files.
 */
namespace lemuroid::saves {

/** Subfolders looked into, and files and folders looked at: a big folder can't stall it. */
inline constexpr int IMPORT_DEPTH = 2;
inline constexpr int IMPORT_ENTRIES = 5000;
/** The most a GBA game saves: Pizza Boy adds its own data after it. */
inline constexpr size_t GBA_SAVE_SIZE = 128 * 1024;

enum class ImportKind { Battery, State };

/** Nothing for files that can't be used: other emulators' own states, screenshots, backups... */
std::optional<ImportKind> importKind(const std::string& fileName);

/** True for the folders that hold the saves inside an emulator's main folder: only they are looked at then. */
bool isSavesFolder(const std::string& name);

/** "Game.state1", "Game.state.auto", "Game.srm" -> "Game"; "Game.gba.slot1.metadata" -> "Game.gba". */
std::string importStem(const std::string& fileName);

/** The console's folder ("gba"), from the folder the file is in or the ROM's extension in its name. */
std::optional<std::string> importSystem(const std::string& folderName, const std::string& fileName);

/** The name here: [romFileName]'s (empty: its own), with RetroArch's endings. */
std::string importedName(const std::string& fileName, const std::string& romFileName);

/** Finds the game a save belongs to: other emulators often name them differently. */
class SaveMatcher {
public:
    struct Game {
        std::string romFileName, title;
        /** The console's folder. */
        std::string system;
        /** For whoever asks: which of its games this is. */
        int index = 0;
    };

    explicit SaveMatcher(const std::vector<Game>& games);

    /** By its ROM's name; then ignoring regions, punctuation and the like, also in the title; then the only one whose name contains the other. */
    const Game* find(const std::string& stem, const std::optional<std::string>& system) const;

private:
    struct Known {
        Game game;
        std::string stem, file, title;
    };
    std::vector<Known> games;
};

} // namespace lemuroid::saves

#endif //LEMUROID_SHARED_IMPORTNAMES_H
