// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit, based on Lemuroid by Filippo Scognamiglio (Bios.kt, BiosManager.kt).

#ifndef LEMUROID_SHARED_BIOS_H
#define LEMUROID_SHARED_BIOS_H

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "catalog/catalog.h"

/** The BIOS files the cores need: which ones the app knows, finds and is missing. */
namespace lemuroid::bios {

enum class Need {
    /** Its games don't start without it. */
    Required,
    /** The core has a stand-in that runs fewer games. */
    Recommended,
    /** Only for the console's own start-up screen. */
    Optional,
};

struct Bios {
    /** Its path in the system (BIOS) folder, e.g. "scph5501.bin" or "fbneo/neogeo.zip". */
    std::string libretroFileName;
    std::string md5;
    std::string description;
    /** The system's catalog id, e.g. "PSX". */
    std::string systemId;
    /** Uppercase CRC32 of a good dump; unknown for files matched by name only. */
    std::optional<std::string> externalCRC32 = std::nullopt;
    std::optional<std::string> externalName = std::nullopt;
    /** Other names the same file goes by (other emulators' names for it). */
    std::vector<std::string> aliases = {};
    /**
     * The sizes a good dump has, when known. A file matched by name only must have one of them, so an
     * unrelated file with a common name ("firmware.bin") isn't taken.
     */
    std::optional<std::vector<int64_t>> sizes = std::nullopt;
    Need need = Need::Required;
    /** One file of a group is enough, e.g. any version of a console for the same region. Only its first is in the lists. */
    std::string group = {};

    const std::string& displayName() const { return externalName ? *externalName : libretroFileName; }
};

/** Every BIOS the app knows, in display order. */
const std::vector<Bios>& supportedBios();

struct Match {
    /** Index in supportedBios(). */
    size_t index;
    /** Matched by checksum (else by name and size). */
    bool byCrc;
};

/** The known BIOS a file is: by its CRC ("0D973C9D"), else by its standard name and size. */
std::optional<Match> find(const std::string& name, int64_t size, const std::optional<std::string>& crc);

/** Whether a file is a known BIOS by its name and size alone (without reading it). */
bool isKnownBiosName(const std::string& name, int64_t size);

/** The one-word labels in parentheses of a title, in order: "Game (Europe) (Rev 1)" -> {"Europe"}. */
std::vector<std::string> titleLabels(const std::string& title);

/**
 * BIOS files missing from [systemDirectory] to run a game named [gameTitle] with [core]. A core's
 * regional files are needed for the regions in the title ("(Europe)"), or all of them when none.
 */
std::vector<std::string> missingBiosFiles(
    const catalog::SystemCoreConfig& core,
    const std::string& gameTitle,
    const std::string& systemDirectory
);

struct Listed {
    /** Index in supportedBios(). */
    size_t index;
    /** It's in the system folder, or another one of its group is. */
    bool found;
};

/** What to show: the files the cores need, one of each group. Those that are there come last. */
std::vector<Listed> listed(const std::string& systemDirectory);

struct CheckedGame {
    /** Its system's database name, and the core it plays with. */
    std::string system, coreId;
    std::string title;
    /** The arcade BIOS it needs and that isn't in any of the places where its core looks: "neogeo.zip". */
    std::string missingArcadeBios = {};
};

struct NeededFile {
    std::string system;
    /** As people know it: "scph5501.bin". */
    std::string file;
    /** Required or Recommended. */
    Need need;
    /** How many of the games it's for. */
    int games;
};

/**
 * The BIOS files that [games] need and that aren't there. The required ones come first, then those of the systems in
 * the catalog's order. One of a group stands for all of it.
 */
std::vector<NeededFile> neededFiles(const std::vector<CheckedGame>& games, const std::string& systemDirectory);

/** Deletes known BIOS files last seen before [timestampMs] (a scan touches the ones it finds). */
void deleteBiosBefore(const std::string& systemDirectory, int64_t timestampMs);

struct Tidied {
    /** File names. */
    std::vector<std::string> moved, removed;
};

/**
 * Leaves one copy of each known BIOS file that is somewhere in [systemDirectory], such as in a folder that the user
 * dropped in it: in the place where its core looks. The other copies go if they are the same, byte by byte, and so do
 * the folders that are empty. Files that differ, and those the app doesn't know, stay as they are.
 */
Tidied tidy(const std::string& systemDirectory);

/**
 * Imports a found BIOS (a scan found [match] at [timestampMs]). Returns the path to copy the file to
 * (the platform writes it to "<path>.tmp" and renames it), or nothing when the copy there is kept
 * and was only marked as seen.
 */
std::optional<std::string> planImport(const std::string& systemDirectory, const Match& match, int64_t timestampMs);

} // namespace lemuroid::bios

#endif //LEMUROID_SHARED_BIOS_H
