// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit, based on Lemuroid by Filippo Scognamiglio (SavesManager.kt, StatesManager.kt).

#ifndef LEMUROID_SHARED_SAVES_H
#define LEMUROID_SHARED_SAVES_H

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

/**
 * Battery saves and save states: file names (RetroArch's, so files can be shared with it),
 * backups, and which copy wins when a save exists in two places. Each platform reads and writes the
 * files; these rules decide what to read, write, move and delete.
 */
namespace lemuroid::saves {

/** State slots besides the autosave (8: with the autosave, they fit on a phone screen). */
constexpr int MAX_STATES = 8;
/** Automatic backups of the autosave and of battery saves, newest first ("<name>.bak1"...). */
constexpr int MAX_AUTOSAVE_BACKUPS = 2;
constexpr int MAX_SAVE_BACKUPS = 2;
constexpr const char* AUTO_BACKUP_SUFFIX = ".bak";
/** Two copies of a save whose dates differ by less than this are taken as the same age. */
constexpr int64_t SYNC_TOLERANCE_MS = 10'000;
/** Failed starts from the autosave before its backups are used instead. */
constexpr int FAILURES_BEFORE_BACKUP = 2;

/** The ROM's file name without its extension: the name of its saves and states. */
std::string romStem(const std::string& romFileName);

/** "Game.srm". */
std::string saveRamName(const std::string& romFileName);
/** RetroArch's other battery save name, "Game.sav". */
std::string savName(const std::string& romFileName);
/** "Game.state.auto": RetroArch's auto state. */
std::string autoSaveName(const std::string& romFileName);
/** "Game.state1" for slot 0 (RetroArch's slot 1). */
std::string slotName(const std::string& romFileName, int slot);
/** "Game.state.auto.bak1" (1 = newest). */
std::string backupName(const std::string& fileName, int index);
/** "Game.state1.metadata": disk, state version and core of a state. */
std::string metadataName(const std::string& stateFileName);
/** State of a preview slot (0 = autosave, 1.. = slots). */
std::string previewSlotName(const std::string& romFileName, int previewSlot);
/** The autosave, its backups and the slots. */
std::vector<std::string> allStateNames(const std::string& romFileName);
/** The autosave and the slots (the states RetroArch makes). */
std::vector<std::string> retroArchStateNames(const std::string& romFileName);
/** "Game.state2.metadata" / "Game.state.auto" -> "Game"; nothing if not a state's file. */
std::optional<std::string> stateStem(const std::string& fileName);

/** Backups to keep of a state this size: 2 up to 5 MB, 1 up to 20 MB, none above. */
int backupsToKeep(int64_t stateFileSize);

/** A file operation of a plan, run in order. */
struct Operation {
    enum class Kind { Delete, Move };
    Kind kind;
    std::string from; // the file deleted or moved
    std::string to;   // where it moves
};

/**
 * Turns state [fileName] (and its metadata) into backup 1, older backups moving down, keeping
 * [keep] backups. [existing]: the names in the folder. Files moved onto an existing name are
 * deleted first.
 */
std::vector<Operation> stateBackupPlan(const std::string& fileName, int keep, const std::set<std::string>& existing);

/**
 * Makes room for a new battery save backup 1: the oldest goes, the others move down. The caller
 * then writes the save as backupName(fileName, 1).
 */
std::vector<Operation> saveBackupPlan(const std::string& fileName, const std::set<std::string>& existing);

/** All bytes the same (0x00 or 0xFF): a save memory with nothing in it. */
bool isBlank(const uint8_t* data, size_t size);

/**
 * Whether the current battery save is kept as a backup before [new] replaces it: when it has
 * progress in it, and [keepBackup] (a session's first write) or the new one is blank.
 */
bool shouldKeepSaveBackup(const uint8_t* current, size_t currentSize, const uint8_t* next, size_t nextSize, bool keepBackup);

/**
 * True if a copy in app storage dated [fallbackTime] goes into the folder: it exists because a
 * write to the folder failed, so it wins unless the folder's copy ([folderTime]) is clearly newer.
 */
bool fallbackWins(std::optional<int64_t> folderTime, int64_t fallbackTime);

/** True if a file dated [time] is at least as new as one dated [otherTime]. */
bool isCurrent(int64_t time, int64_t otherTime);

/**
 * Which autosave backup to start from after [failedStarts] starts that never got going (1 =
 * newest), or nothing for the autosave itself. Past the last backup, 0: start without any.
 */
std::optional<int> backupToUse(int failedStarts);

struct StateMetadata {
    int diskIndex = 0;
    int version = 0;
    /** The core that made the state (states are kept per system; another core's aren't loaded). */
    std::optional<std::string> coreName;
    /** Autosaves: saveCrc() of the game's own save as it was then. */
    std::optional<std::string> saveCrc;
};

/** The metadata file's JSON (default values left out). */
std::string encodeMetadata(const StateMetadata& metadata);
/** Read from the metadata file's JSON; defaults if it can't be read. */
StateMetadata decodeMetadata(const std::string& json);

/** What tells one battery save from another in an autosave's metadata. */
std::string saveCrc(const uint8_t* save, size_t size);

/**
 * Whether a game starts from its own save instead of its autosave, which has a save inside that would
 * take its place. It does when the save isn't the one of the autosave's time ([autoSaveCrc]): played
 * without autosaves, copied by hand, imported or synced, whatever its date. The dates decide only for
 * an autosave that doesn't tell (RetroArch's).
 */
bool saveReplacesAutoSave(const std::optional<std::string>& autoSaveCrc, const uint8_t* save, size_t size,
                          int64_t saveTime, int64_t autoSaveTime);

/**
 * Where a core writes its own save files when they live in the NeoBandit folder, inside saves/
 * (FBNeo: "", it adds "fbneo/" itself; MAME 2003-Plus: "mame"); nothing for the app's saves folder.
 */
std::optional<std::string> coreSavesInMainFolder(const std::string& coreId);

/** A core's compiled-shader cache: the option that turns it on and its folder in the saves folder. */
struct ShaderCache {
    std::string option;
    std::string folder;
};

/**
 * The core's shader cache, if it keeps one there (Azahar: saves/Azahar/shaders). It's deleted when
 * the option is turned off, to free the space. A core update needs nothing: Azahar marks the cache
 * with its version and rebuilds what an older version made.
 */
std::optional<ShaderCache> shaderCache(const std::string& coreId);

} // namespace lemuroid::saves

#endif //LEMUROID_SHARED_SAVES_H
