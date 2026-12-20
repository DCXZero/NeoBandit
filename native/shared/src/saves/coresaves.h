// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: CoreSavesBackup.kt.

#ifndef LEMUROID_SHARED_CORESAVES_H
#define LEMUROID_SHARED_CORESAVES_H

#include <cstdint>
#include <optional>
#include <string>

/**
 * The saves cores write themselves (PSP SAVEDATA, 3DS saves, DOS, Dreamcast VMUs...): which files in
 * the app's saves folder are save data, to back up (Lemuroid-S/saves/core-saves-backup) and show in
 * the file manager. Installed content and system files (3DS titles, PSP SYSTEM, shaders...) aren't.
 */
namespace lemuroid::coresaves {

/** Lemuroid-S/saves/core-saves-backup. */
constexpr const char* BACKUP_FOLDER = "core-saves-backup";
/** Bigger files aren't backed up. */
constexpr int64_t MAX_FILE_BYTES = 50LL * 1024 * 1024;

/** The folder a core's files all sit in ("psp", "azahar"), if it has one of its own. */
std::optional<std::string> ownedRoot(const std::string& coreId);

/**
 * Whether [path] (inside the app's saves folder, "/"-separated) is in scope for a core: its own
 * folder for the cores with one ([owned]), every other core's files for the rest.
 */
bool inScope(const std::string& path, const std::optional<std::string>& owned);

/** Whether the folder [path] can hold save data (for walking: parents of save folders count). */
bool isCoreSaveFolder(const std::string& path);

/** Whether the file [path] is save data to back up, at [size] bytes (0 when not known yet). */
bool isCoreSave(const std::string& path, int64_t size);

/** True if [name] (lowercase) is [file] or one of its ".bakN" backups. */
bool isFileOrBackup(const std::string& name, const std::string& file);

/** Backups kept of a backed-up file this size: 2 up to 5 MB, 1 up to 20 MB, none above. */
int backupsToKeep(int64_t size);

/** What's recorded of a backed-up file: "size,modified". */
std::string stamp(int64_t size, int64_t modified);

} // namespace lemuroid::coresaves

#endif //LEMUROID_SHARED_CORESAVES_H
