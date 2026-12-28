// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

/**
 * The app's files. What matters is in one folder laid out as NeoBandit's on Android (ROMS, bios, saves/<system>,
 * states/<system>), so that folder can be copied from a phone and back. What can be made or downloaded
 * again is in another one: the first is in Documents, which OneDrive often syncs, and that can damage a
 * database in use. Paths are UTF-8.
 */
namespace lemuroid::catalog { struct GameSystem; }

namespace app {

class DataFolder {
public:
    /** Creates what's missing. Throws if they can't be written to. [local]: for what can be made again. */
    DataFolder(std::string root, std::string local);

    const std::string& root() const { return path; }
    /** For games, looked in besides the user's own folders. */
    std::string roms() const;
    std::string roms(const lemuroid::catalog::GameSystem& system) const;
    /** Makes it the first time, with a folder for each system as on Android. */
    void createRoms() const;
    std::string bios() const;
    /** saves/<system>, created. */
    std::string saves(const std::string& system) const;
    /** Where the core keeps its compiled shaders; empty if it doesn't. */
    std::string shaderCache(const std::string& coreId) const;
    /** states/<system>, created. */
    std::string states(const std::string& system) const;
    /** cheats/<system>, created. */
    std::string cheats(const std::string& system) const;
    /** The pictures of the save states: state-previews/<core>, created. */
    std::string previews(const std::string& core) const;
    /** An empty folder for a game taken out of its zip. */
    std::string newCache() const;
    std::string settingsFile() const;
    /** See DriverStarts. */
    std::string vulkanFile() const;
    std::string direct3DFile() const;
    /** Favorites, play time and the user's names for games. */
    std::string playedFile() const;
    std::string libraryFile() const;
    std::string covers() const;
    /** The account of Google Drive, and what was synced. */
    std::string driveFile() const;
    /** The covers the user chose, by system. */
    std::string ownCovers() const;
    std::string logFile() const;
    /** Says that a game is starting from its autosave (see Session). */
    std::string startFile() const;

private:
    std::string path, local;
};

std::optional<std::vector<uint8_t>> readFile(const std::string& path);

/** Replaces the file in one go: a crash or a full disk leaves the old one. */
bool writeFile(const std::string& path, const void* data, size_t size);

/** The names of the files in a folder. */
std::vector<std::string> fileNames(const std::string& folder);

} // namespace app
