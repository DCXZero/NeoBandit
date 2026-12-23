// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S, based on Lemuroid by Filippo Scognamiglio (LibretroDBMetadataProvider.kt).

#include "metadata.h"

#include <algorithm>
#include <set>
#include <string_view>

#include "../catalog/catalog.h"
#include "../util/files.h"

namespace lemuroid::metadata {

namespace {

/** BIOS and support ROM sets (FBNeo's dat and MAME 2003-Plus), never listed as games. */
const std::set<std::string> ARCADE_BIOS = {
    "atarisy1", "bubsys", "cchip", "decocass", "isgsm", "midssio", "namcoc69", "namcoc70",
    "namcoc75", "neocdz", "neogeo", "nmk004", "pgm", "skns", "ym2608", "cvs", "playch10",
    "stvbios", "konamigx", "cpzn1", "cpzn2", "tps", "taitofx1", "taitogn", "qsound", "nss",
    "megatech", "megaplay", "acpsx",
};

/**
 * Folder names that mark arcade ROMs (ES-DE names plus Lemuroid's). Arcade ROMs are short names
 * like "sf2.zip", so they're only matched inside one of these folders.
 */
const std::set<std::string> ARCADE_FOLDERS = {"arcade", "fbneo", "mame", "mame2003plus", "mame2003-plus", "fba"};

/** A full 80-minute CD as a raw image is ~847 MB; anything above 1 GB is a DVD. */
constexpr int64_t PSX_MAX_DISC_SIZE = 1'000'000'000LL;
const std::set<std::string> PSX_SINGLE_DISC_EXTENSIONS = {"iso", "bin", "img", "chd"};

std::string extensionOf(const std::string& name) {
    auto dot = name.rfind('.');
    return dot == std::string::npos ? std::string() : files::lowercase(name.substr(dot + 1));
}

std::string withoutExtension(const std::string& name) {
    auto dot = name.rfind('.');
    return dot == std::string::npos ? name : name.substr(0, dot);
}

/** The folders of a lowercased path (the file name, its last part, left out). */
std::vector<std::string> folders(const std::string& path) {
    std::vector<std::string> parts;
    std::string current;
    for (char c : path) {
        if (c == '/' || c == ':') {
            parts.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    return parts; // the text after the last separator is the file name
}

bool isInArcadeFolder(const std::optional<std::string>& path) {
    if (!path) return false;
    for (const auto& folder : folders(files::lowercase(*path))) {
        if (ARCADE_FOLDERS.count(folder)) return true;
    }
    return false;
}

/**
 * True if the path mentions the system: its database name anywhere in the path, or its ES-DE
 * folder name ("dreamcast", "sg-1000"...) as one of the folders.
 */
bool parentContainsSystem(const std::optional<std::string>& parent, const catalog::GameSystem& system) {
    if (!parent) return false;
    std::string path = files::lowercase(*parent);
    if (path.find(system.dbName) != std::string::npos) return true;
    if (system.folder.empty()) return false;
    auto parts = folders(path);
    return std::find(parts.begin(), parts.end(), system.folder) != parts.end();
}

/** Thrown when a database row names no system or an unknown one: the file is skipped. */
struct UnknownSystem {};

const catalog::GameSystem& systemOf(const Rom& rom) {
    const catalog::GameSystem* system = rom.system ? catalog::findSystemByDbName(*rom.system) : nullptr;
    if (!system) throw UnknownSystem();
    return *system;
}

GameMetadata fromRom(const Rom& rom) {
    const auto& system = systemOf(rom);
    return GameMetadata{
        // Arcade games show FBNeo's own titles; covers still use libretro's names.
        .name = rom.title ? rom.title : rom.name,
        .system = rom.system,
        .romName = rom.romName,
        .developer = rom.developer,
        .thumbnail = rom.name ? std::optional(coverUrl(system.dbName, *rom.name)) : std::nullopt,
        .score = rom.score,
    };
}

GameMetadata fromFile(const File& file, const catalog::GameSystem& system) {
    return GameMetadata{
        .name = withoutExtension(file.name),
        .system = system.dbName,
        .romName = file.name,
        .developer = std::nullopt,
        .thumbnail = std::nullopt,
        .score = std::nullopt,
    };
}

std::optional<GameMetadata> findArcadeGame(const File& file, const Candidates& candidates) {
    if (!needsArcadeLookup(file)) return std::nullopt;
    for (const auto& system : arcadeSystems()) {
        for (const auto& rom : candidates.arcade) {
            if (rom.system == system) return fromRom(rom);
        }
    }
    return std::nullopt;
}

/**
 * The game of a row found by its file's name. The database has hacks and translations under the name
 * of the game they're made from ("Pokemon Glazed [Hack by ...]", in "Pokemon - Emerald Version (USA,
 * Europe).gba"): a file with that name is the original.
 */
GameMetadata fromFileName(const File& file, const Rom& rom) {
    const std::string original = withoutExtension(file.name);
    const auto has = [](const std::string& text, std::string_view part) { return text.find(part) != std::string::npos; };
    const bool changed = rom.name && *rom.name != original && (has(*rom.name, "[Hack by ") || has(*rom.name, "[T-") || has(*rom.name, "[T+"));
    // Named after a region, with none of the tags of what was changed.
    if (!changed || !has(original, "(") || has(original, "[")) return fromRom(rom);
    // Whoever made the hack didn't make the original.
    Rom game;
    game.name = original;
    game.system = rom.system;
    game.romName = rom.romName;
    return fromRom(game);
}

std::optional<GameMetadata> findByFilename(const File& file, const Candidates& candidates) {
    const auto& rom = candidates.byFileName;
    if (!rom || !systemOf(*rom).scanOptions.scanByFilename) return std::nullopt;
    return fromFileName(file, *rom);
}

std::optional<GameMetadata> findByPathAndFilename(const File& file, const Candidates& candidates) {
    const auto& rom = candidates.byFileName;
    if (!rom) return std::nullopt;
    const auto& system = systemOf(*rom);
    if (!system.scanOptions.scanByPathAndFilename || !parentContainsSystem(file.path, system)) return std::nullopt;
    return fromFileName(file, *rom);
}

std::optional<GameMetadata> findByUniqueExtension(const File& file) {
    const auto* system = catalog::findByUniqueExtension(extensionOf(file.name));
    if (!system || !system->scanOptions.scanByUniqueExtension) return std::nullopt;
    return fromFile(file, *system);
}

std::optional<GameMetadata> findByKnownSystem(const File& file) {
    if (!file.systemDbName) return std::nullopt;
    const auto* system = catalog::findSystemByDbName(*file.systemDbName);
    if (!system) return std::nullopt;
    return fromFile(file, *system);
}

std::optional<GameMetadata> findByPathAndSupportedExtension(const File& file) {
    // Longest names first, so "gba" wins over "gb".
    std::vector<const catalog::GameSystem*> systems;
    for (const auto& system : catalog::allSystems()) systems.push_back(&system);
    std::stable_sort(systems.begin(), systems.end(), [](auto* a, auto* b) { return a->dbName.size() > b->dbName.size(); });

    std::string extension = extensionOf(file.name);
    for (const auto* system : systems) {
        if (!parentContainsSystem(file.path, *system)) continue;
        if (!system->scanOptions.scanByPathAndSupportedExtensions) continue;
        const auto& extensions = system->extensions();
        if (std::find(extensions.begin(), extensions.end(), extension) != extensions.end()) return fromFile(file, *system);
    }
    return std::nullopt;
}

} // namespace

const std::vector<std::string>& arcadeSystems() {
    static const std::vector<std::string> systems = {"fbneo", "mame2003plus"};
    return systems;
}

bool isArcadeBios(const File& file) {
    return extensionOf(file.name) == "zip" && ARCADE_BIOS.count(files::lowercase(withoutExtension(file.name))) &&
        isInArcadeFolder(file.path);
}

bool needsArcadeLookup(const File& file) {
    return extensionOf(file.name) == "zip" && isInArcadeFolder(file.path);
}

bool needsCrcLookup(const File& file) {
    return file.crc && *file.crc != "0";
}

/** Start-up files of add-ons (Famicom Disk System, N64 disk drive) that would go for games by their folder's name. */
bool isAddOnBios(const File& file) {
    static const std::set<std::string> names = {"fdsbios", "disksys", "ipl", "64dd_ipl"};
    return names.count(files::lowercase(withoutExtension(file.name))) > 0;
}

std::optional<GameMetadata> identify(const File& file, const Candidates& candidates) {
    if (isArcadeBios(file) || isAddOnBios(file)) return std::nullopt;

    std::optional<GameMetadata> metadata;
    try {
        if (needsCrcLookup(file) && candidates.byCrc) metadata = fromRom(*candidates.byCrc);
        if (!metadata && file.serial && candidates.bySerial) metadata = fromRom(*candidates.bySerial);
        if (!metadata) metadata = findArcadeGame(file, candidates);
        if (!metadata) metadata = findByFilename(file, candidates);
        if (!metadata) metadata = findByPathAndFilename(file, candidates);
        if (!metadata) metadata = findByUniqueExtension(file);
        if (!metadata) metadata = findByKnownSystem(file);
        if (!metadata) metadata = findByPathAndSupportedExtension(file);
    } catch (const UnknownSystem&) {
        return std::nullopt;
    }

    // PS2 discs have the same "PLAYSTATION" header (and serials like SLUS/SLES) as PS1 discs, so
    // they'd be listed as PS1 games. A "PS1" disc bigger than any CD is a DVD: a PS2 game, which
    // isn't supported. Multi-disc .pbp/.m3u sets can be larger, and a .cue is only a track list,
    // so only single disc images are checked (a CHD is compressed: a PS1 one is always well
    // under 1 GB).
    if (metadata && metadata->system == "psx" && PSX_SINGLE_DISC_EXTENSIONS.count(extensionOf(file.name)) &&
        file.size > PSX_MAX_DISC_SIZE) {
        return std::nullopt;
    }
    return metadata;
}

std::string coverUrl(const std::string& systemDbName, const std::string& name) {
    const auto* system = catalog::findSystemByDbName(systemDbName);
    std::string systemName = system ? system->libretroFullName : systemDbName;
    // MAME 2003-Plus has no thumbnails of its own in the libretro database.
    if (systemDbName == "mame2003plus") systemName = "MAME";

    std::string thumbName = name;
    for (char& c : thumbName) {
        if (std::string_view("&*/:`<>?\\|").find(c) != std::string_view::npos) c = '_';
    }
    return "https://thumbnails.libretro.com/" + systemName + "/Named_Boxarts/" + thumbName + ".png";
}

} // namespace lemuroid::metadata
