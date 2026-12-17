package com.swordfish.lemuroid.lib.saves

import com.swordfish.lemuroid.common.kotlin.readBytesAtomic
import com.swordfish.lemuroid.common.kotlin.runCatchingWithRetry
import com.swordfish.lemuroid.common.kotlin.writeBytesAtomic
import com.swordfish.lemuroid.lib.library.SystemCoreConfig
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.saves.migrators.getSavesMigrator
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.lemuroid.lib.storage.LowStorage
import com.swordfish.lemuroid.lib.storage.NoStorageException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import timber.log.Timber
import java.io.File

/**
 * In-game (battery) saves. They live only in the SAVES folder ([ExternalSavesStorage]): the
 * Lemuroid-S folder (saves/<system>/<rom>.srm) or the ROMs folder. App storage is a fallback used
 * while that folder can't be reached; anything left there moves into the folder on the next access.
 */
class SavesManager(
    private val directoriesManager: DirectoriesManager,
    private val externalSavesStorage: ExternalSavesStorage,
) {
    suspend fun getSaveRAM(
        game: Game,
        systemCoreConfig: SystemCoreConfig,
    ): ByteArray? =
        withContext(Dispatchers.IO) {
            val result =
                runCatchingWithRetry(FILE_ACCESS_RETRIES) {
                    val save = findSave(game, readData = true)
                    if (save != null && save.data.isNotEmpty()) {
                        save.data
                    } else {
                        val savesMigrator = systemCoreConfig.getSavesMigrator()
                        savesMigrator?.loadPreviousSaveForGame(game, directoriesManager)
                    }
                }
            // Lemuroid-S: a save that couldn't be read must stop the game from loading: starting with
            // no save would later overwrite the real one.
            result.getOrThrow()
        }

    /**
     * Writes [game]'s battery save. Lemuroid-S: an unchanged save isn't written again, and the current
     * save is kept as a backup ("<name>.srm.bak1", up to five) when [keepBackup] is true (a game session's first write)
     * or when a blank save would replace one with progress in it.
     */
    suspend fun setSaveRAM(
        game: Game,
        data: ByteArray,
        keepBackup: Boolean = false,
    ) {
        if (data.isEmpty()) return
        withContext(Dispatchers.IO) {
            val fileName = getSaveRAMFileName(game)
            val fallbackFile = getFallbackFile(fileName)
            val savedToFolder =
                ExternalSavesStorage.safely("write save") {
                    val folder = externalSavesStorage.savesFolder(game) ?: return@safely false
                    // Moved in first, so it's the save compared and kept below.
                    moveFallbackToFolder(fallbackFile, folder)
                    val current = runCatching { folder.read(fileName)?.data }.getOrNull()
                    // Kept even when unchanged: the backup is the save as it was when the session began.
                    if (current != null && shouldKeepBackup(current, data, keepBackup)) {
                        runCatching { keepBackup(folder, fileName, current) }
                            .onFailure { Timber.w(it, "Could not keep the previous save of ${game.title}") }
                    }
                    if (current == null || !current.contentEquals(data)) folder.write(fileName, data)
                    true
                } == true

            if (savedToFolder) {
                fallbackFile.delete()
            } else {
                // Lemuroid-S: with too little room nothing is written: the old save stays as it is.
                if (!LowStorage.hasRoomForSave(fallbackFile.parentFile ?: fallbackFile, data.size.toLong())) {
                    throw NoStorageException("No room to write $fileName")
                }
                runCatchingWithRetry(FILE_ACCESS_RETRIES) {
                    val current = fallbackFile.takeIf { it.exists() }?.readBytesAtomic()
                    if (current != null && shouldKeepBackup(current, data, keepBackup)) {
                        runCatching { keepFallbackBackup(fileName, current) }
                    }
                    if (current == null || !current.contentEquals(data)) fallbackFile.writeBytesAtomic(data)
                }
            }
        }
    }

    /** Keeps [data] as "<name>.bak1", older backups moving down a place (up to [MAX_BACKUPS]). */
    private fun keepBackup(
        folder: ExternalSavesStorage.SaveFolder,
        fileName: String,
        data: ByteArray,
    ) {
        val names = folder.lastModifiedTimes().keys
        val newest = backupName(fileName, 1)
        // Nothing new to keep: the newest backup already holds it.
        if (newest in names && folder.read(newest)?.data?.contentEquals(data) == true) return
        if (backupName(fileName, MAX_BACKUPS) in names) folder.delete(backupName(fileName, MAX_BACKUPS))
        for (index in MAX_BACKUPS - 1 downTo 1) {
            val from = backupName(fileName, index)
            if (from in names) folder.move(from, backupName(fileName, index + 1))
        }
        folder.write(newest, data)
    }

    private fun keepFallbackBackup(
        fileName: String,
        data: ByteArray,
    ) {
        val newest = getFallbackFile(backupName(fileName, 1))
        if (newest.exists() && newest.readBytesAtomic().contentEquals(data)) return
        getFallbackFile(backupName(fileName, MAX_BACKUPS)).delete()
        for (index in MAX_BACKUPS - 1 downTo 1) {
            val from = getFallbackFile(backupName(fileName, index))
            val to = getFallbackFile(backupName(fileName, index + 1))
            if (from.exists() && !from.renameTo(to)) {
                to.writeBytesAtomic(from.readBytesAtomic())
                from.delete()
            }
        }
        newest.writeBytesAtomic(data)
    }

    /** "Game.srm.bak1" (newest) to ".bak5"; import backups are ".backup1"... */
    private fun backupName(
        fileName: String,
        index: Int,
    ) = "$fileName${StatesManager.AUTO_BACKUP_SUFFIX}$index"

    private fun shouldKeepBackup(
        current: ByteArray,
        new: ByteArray,
        keepBackup: Boolean,
    ): Boolean = current.isNotEmpty() && !current.isBlank() && (keepBackup || new.isBlank())

    /** All bytes the same (0x00 or 0xFF): a save memory with nothing in it. */
    private fun ByteArray.isBlank(): Boolean = all { it == this[0] }

    suspend fun getSaveRAMInfo(game: Game): SaveInfo =
        withContext(Dispatchers.IO) {
            val save = findSave(game, readData = false)
            SaveInfo(save != null, save?.lastModified ?: 0)
        }

    /** Moves [game]'s battery save from app storage into the SAVES folder, if one is left there. */
    suspend fun moveFallbackToFolder(game: Game) {
        withContext(Dispatchers.IO) {
            ExternalSavesStorage.safely("move save") {
                val folder = externalSavesStorage.savesFolder(game) ?: return@safely
                moveFallbackToFolder(getFallbackFile(getSaveRAMFileName(game)), folder)
            }
        }
    }

    /**
     * Finds [game]'s save: in its SAVES folder (also under RetroArch's ".sav" name), then among
     * imported saves at the top of the saves folder, then in app storage. With [readData] false only
     * the date is read.
     */
    private fun findSave(
        game: Game,
        readData: Boolean,
    ): ExternalSavesStorage.ExternalFile? {
        val fileName = getSaveRAMFileName(game)
        val savName = fileName.removeSuffix(".srm") + ".sav"
        val fallbackFile = getFallbackFile(fileName)

        // Lemuroid-S: read errors are thrown, not treated as "no save" (see getSaveRAM).
        val fromFolder =
            try {
                externalSavesStorage.savesFolder(game)?.let { folder ->
                    moveFallbackToFolder(fallbackFile, folder)
                    listOfNotNull(folder, externalSavesStorage.importedSavesFolder())
                        .firstNotNullOfOrNull { it.find(fileName, readData) ?: it.find(savName, readData) }
                }
            } catch (e: Exception) {
                com.swordfish.lemuroid.lib.storage.DocumentFolder
                    .clearKnownFolders()
                throw e
            }
        if (fromFolder != null) return fromFolder

        if (!fallbackFile.exists() || fallbackFile.length() == 0L) return null
        val data = if (readData) fallbackFile.readBytesAtomic() else ByteArray(0)
        return ExternalSavesStorage.ExternalFile(data, fallbackFile.lastModified())
    }

    private fun ExternalSavesStorage.SaveFolder.find(
        fileName: String,
        readData: Boolean,
    ): ExternalSavesStorage.ExternalFile? {
        val lastModified = lastModifiedTimes()[fileName] ?: return null
        if (!readData) return ExternalSavesStorage.ExternalFile(ByteArray(0), lastModified)
        return read(fileName)?.takeIf { it.data.isNotEmpty() }
    }

    /** Copies [file] into [folder] unless the folder's copy is clearly newer, then deletes [file]. */
    private fun moveFallbackToFolder(
        file: File,
        folder: ExternalSavesStorage.SaveFolder,
    ) {
        if (!file.exists()) return
        if (file.length() > 0) {
            val folderTime = folder.lastModifiedTimes()[file.name]
            // The copy in app storage exists because a write to the folder failed, so it wins unless
            // the folder's copy is clearly newer.
            if (folderTime == null || folderTime <= file.lastModified() + SYNC_TOLERANCE_MS) {
                // Lemuroid-S: the app copy may come from a session played while the folder couldn't be
                // reached: keep the folder's copy as "<name>.backupN" rather than losing it.
                if (folderTime != null) folder.backup(file.name)
                folder.write(file.name, file.readBytesAtomic())
            }
        }
        file.delete()
    }

    fun saveRAMFileName(game: Game) = getSaveRAMFileName(game)

    private fun getFallbackFile(fileName: String): File = File(directoriesManager.getSavesDirectory(), fileName)

    /** This name should make it compatible with RetroArch so that users can freely sync saves across the two application. */
    private fun getSaveRAMFileName(game: Game) = "${game.fileName.substringBeforeLast(".")}.srm"

    companion object {
        private const val FILE_ACCESS_RETRIES = 3
        private const val MAX_BACKUPS = 5
        const val SYNC_TOLERANCE_MS = 10_000L
    }
}
