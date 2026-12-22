// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S, based on Lemuroid by Filippo Scognamiglio (LibretroDBMetadataProvider.kt).

#ifndef LEMUROID_SHARED_METADATA_H
#define LEMUROID_SHARED_METADATA_H

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

/**
 * Identifies the game in a ROM file: from the game database (by CRC, serial or file name), else
 * from the file's extension or the folder it is in.
 *
 * The database stays with each platform (Room on Android, sqlite elsewhere): the platform looks up
 * the candidates listed in Candidates and this code decides.
 */
namespace lemuroid::metadata {

/** A game database row. */
struct Rom {
    std::optional<std::string> name;
    std::optional<std::string> system; // database name, e.g. "nes"
    std::optional<std::string> romName;
    std::optional<std::string> developer;
    /** The name to show when it differs from name (which also names the covers). */
    std::optional<std::string> title;
    std::optional<int> score;
};

struct File {
    std::string name;
    int64_t size = 0;
    std::optional<std::string> crc;    // as stored in the database (uppercase hex)
    std::optional<std::string> serial;
    /** The file's path (folders separated by '/' or ':'), the file name last. */
    std::optional<std::string> path;
    /** Database name of the system found by the serial scanner. */
    std::optional<std::string> systemDbName;
};

/** Database rows the platform looks up for a file. */
struct Candidates {
    /** The row whose crc32 is the file's CRC (when crc isn't empty or "0"). */
    std::optional<Rom> byCrc;
    /** The row with the file's serial (when it has one). */
    std::optional<Rom> bySerial;
    /** Of several, the one with the file's own name: the others are hacks and translations of it. */
    /** The first row whose romName is the file's name. */
    std::optional<Rom> byFileName;
    /** Rows whose romName is the file's name in arcadeSystems() (only when needsArcadeLookup()). */
    std::vector<Rom> arcade;
};

struct GameMetadata {
    std::optional<std::string> name;
    std::optional<std::string> system;
    std::optional<std::string> romName;
    std::optional<std::string> developer;
    std::optional<std::string> thumbnail;
    std::optional<int> score;
};

/** Arcade systems in order of preference: FBNeo first, MAME 2003-Plus as fallback. */
const std::vector<std::string>& arcadeSystems();

/** True if the file is a BIOS or support set next to arcade games: not a game. */
bool isArcadeBios(const File& file);

/** True if the platform should look up Candidates::arcade (a zip in an arcade folder). */
bool needsArcadeLookup(const File& file);

/** True if Candidates::byCrc should be looked up. */
bool needsCrcLookup(const File& file);

/** The game in the file, or nothing (unknown file, BIOS, or a PS2 disc). */
std::optional<GameMetadata> identify(const File& file, const Candidates& candidates);

/** The libretro thumbnail URL of a game's box art. */
std::string coverUrl(const std::string& systemDbName, const std::string& name);

} // namespace lemuroid::metadata

#endif //LEMUROID_SHARED_METADATA_H
