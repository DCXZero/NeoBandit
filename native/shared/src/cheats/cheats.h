// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: Cheat.kt, ChtFile.kt, CheatFileImport.kt, CheatIndex.kt, CheatStore.kt, FbneoCheats.kt.

#ifndef LEMUROID_SHARED_CHEATS_H
#define LEMUROID_SHARED_CHEATS_H

#include <cstddef>
#include <string>
#include <vector>

/**
 * Cheats: RetroArch's .cht files (libretro's cheat database, kept per game in Lemuroid-S/cheats/
 * <system>/<game>.cht), mGBA's files, finding a game's files in the database, and FBNeo's own
 * cheats (core options). Downloading and storing the files is up to each platform.
 */
namespace lemuroid::cheats {

/**
 * One cheat, as in RetroArch's .cht files. A cheat with several code lines is still one cheat: its
 * lines are joined with "+" in code, and the core applies them together.
 */
struct Cheat {
    std::string description;
    std::string code;
    /** Added or imported by the user, rather than from libretro's database. */
    bool custom = false;
    /** Shown at the top of its section. */
    bool pinned = false;

    bool operator==(const Cheat&) const = default;
};

/** A code typed by the user, one line per code line, as stored in .cht files ("line+line"). */
std::string codeFromLines(const std::string& text);
/** A code's lines, for showing it. */
std::vector<std::string> codeLines(const std::string& code);
/** The code compared between cheats: uppercase, without spaces. */
std::string normalizedCode(const std::string& code);

/** The cheats of a RetroArch .cht file (memory-search cheats, which have no code, are skipped). */
std::vector<Cheat> parseCht(const std::string& text);
/**
 * A .cht file of [cheats], all turned off (every game starts with its cheats off). The user's own
 * and pinned ones are marked with "cheatN_lemuroids_custom/pinned = true", which RetroArch ignores.
 */
std::string writeCht(const std::vector<Cheat>& cheats);
/** A file picked by the user: RetroArch's .cht, or mGBA's ("# Name" then code lines). */
std::vector<Cheat> parseImport(const std::string& text);
/** True if downloaded text is a .cht file (not, say, a Wi-Fi login page). */
bool looksLikeCht(const std::string& text);

/**
 * Whether [code] (lines joined with '+') looks like real cheat codes: every line is made of hex numbers
 * (optionally 0x- or $-prefixed; ? * # or X for digits the user fills in), Game Genie letters or PSP
 * CWCheat markers, separated by spaces, ':', ';', '-', ',' or '.'. Checked against RetroArch's whole
 * cheat database: every format of the systems Lemuroid-S runs passes.
 */
bool isValidCode(const std::string& code);
bool isValidCodeLine(const std::string& line);

constexpr size_t MAX_CODE_LINES = 8192;
constexpr size_t MAX_CODE_LINE_LENGTH = 4096;
constexpr size_t MAX_DESCRIPTION_LENGTH = 200;
constexpr size_t MAX_IMPORTED_CHEATS = 5000;

/** [description] on one line, without control characters, at most MAX_DESCRIPTION_LENGTH bytes. */
std::string cleanDescription(const std::string& description);

struct ImportResult {
    std::vector<Cheat> cheats;
    /** Cheats left out: codes that aren't valid, or past MAX_IMPORTED_CHEATS. */
    int skipped = 0;
};

/** A file picked by the user: [parseImport], keeping only valid cheats (see [isValidCode]). */
ImportResult importCheats(const std::string& text);

/** A game's .cht file name, from its title. */
std::string chtFileName(const std::string& gameTitle);

/**
 * Database cheats from several files of a game (e.g. "(USA)" and "(USA, Europe)"), merged: the same
 * code is kept once.
 */
std::vector<Cheat> mergeDownloaded(const std::vector<std::vector<Cheat>>& files);

/** [current] with the cheats of an imported file added as the user's own, skipping known codes. */
std::vector<Cheat> addImported(const std::vector<Cheat>& current, const std::vector<Cheat>& imported, int& added);

/**
 * [current] after downloading the game's database cheats again: deleted ones come back, in the
 * database's order, pinned ones stay pinned, the user's own aren't touched, and database cheats no
 * longer in the database stay. [restored]: how many came back.
 */
std::vector<Cheat> restoreDatabase(const std::vector<Cheat>& current, const std::vector<Cheat>& downloaded, int& restored);

/** The same cheat while the game runs: same description, code and origin (pinning aside). */
bool sameCheat(const Cheat& a, const Cheat& b);
/** [current] without [removed] (the user's own are gone for good; database ones can be restored). */
std::vector<Cheat> removeCheats(const std::vector<Cheat>& current, const std::vector<Cheat>& removed);
/** [current] with [old] replaced by [edited], in the same place. */
std::vector<Cheat> editCheat(const std::vector<Cheat>& current, const Cheat& old, const Cheat& edited);
/** [current] with [which] pinned to the top of their section, or unpinned. */
std::vector<Cheat> setPinned(const std::vector<Cheat>& current, const std::vector<Cheat>& which, bool pinned);

/**
 * Whether a core really applies cheats (its retro_cheat_set does something; in the others it's
 * empty). Checked in the core libraries of the cores snapshot. [coreId]: e.g. "SNES9X".
 */
bool coreAppliesCheats(const std::string& coreId);

/**
 * The cheats that are on ([codes]), as the core [coreId] can take them, one string per
 * retro_cheat_set call. Some cores copy a cheat into a fixed buffer (snes9x and PicoDrive overflow
 * it, Genesis Plus GX, PCE Fast and FCEUmm cut it off; Mupen64Plus takes at most 256 numbers), so
 * longer cheats are split between their lines ('+'), never inside one. A line too long for the
 * core on its own is left out. Other cores get the codes as they are.
 */
std::vector<std::string> codesForCore(const std::string& coreId, const std::vector<std::string>& codes);

/**
 * The libretro database's cheat file names (cht/<system>/<name>.cht), from the index shipped with
 * the app: "#<system>" lines, each followed by its files' names.
 */
class Index {
public:
    explicit Index(const std::string& text);

    /**
     * The files for a game called [gameName] on [system] (libretro's name): the file of that name,
     * else files of the same game in the same region (merged), else in any region; at most 4.
     */
    std::vector<std::string> match(const std::string& system, const std::string& gameName) const;

private:
    std::vector<std::pair<std::string, std::vector<std::string>>> systems;
};

namespace fbneo {

/** One of FBNeo's cheats: off (its first value) or one of its other values. */
struct Option {
    std::string key;
    std::string name;
    /** Values as the core knows them ("1 - Enabled"), the first one being off. */
    std::vector<std::string> values;
};

struct Variable {
    std::string key;
    std::string description; // "[Cheat][...] Name; 0 - Disabled|1 - Enabled"
};

/** The cheats among FBNeo's core options, in the file's order. */
std::vector<Option> parseOptions(const std::vector<Variable>& variables);
/** "1 - Enabled" -> "Enabled". */
std::string label(const std::string& value);
/** The files a cheat file includes (`include "parent"`). */
std::vector<std::string> includes(const std::string& text);
/** True if downloaded text is an FBNeo cheat file. */
bool looksLikeCheatFile(const std::string& text);
/** A name usable as a file name: letters, digits, "_" and "-". */
bool isValidName(const std::string& name);
/** The romset of a game's file ("sf2.zip" -> "sf2"), if valid. */
std::string romset(const std::string& fileName);
/** The cheat file in FBNeo's cheat archive at [path] ("FBNeo-cheats-master/cheats/sf2.ini" -> "sf2"), or "". */
std::string archiveEntryName(const std::string& path);

} // namespace fbneo

} // namespace lemuroid::cheats

#endif //LEMUROID_SHARED_CHEATS_H
