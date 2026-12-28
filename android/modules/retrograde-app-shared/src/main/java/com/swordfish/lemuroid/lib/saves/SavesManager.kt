package com.swordfish.lemuroid.lib.saves

import com.swordfish.lemuroid.common.kotlin.readBytesAtomic
import com.swordfish.lemuroid.common.kotlin.runCatchingWithRetry
import com.swordfish.lemuroid.common.kotlin.writeBytesAtomic
import com.swordfish.lemuroid.lib.library.SystemCoreConfig
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.nativelib.NativeSaves
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.lemuroid.lib.storage.LowStorage
import com.swordfish.lemuroid.lib.storage.NoStorageException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import timber.log.Timber
import java.io.File

/**
 * In-game (battery) saves. They live only in the NeoBandit folder ([ExternalSavesStorage]):
 * saves/<system>/<rom>.srm. App storage is a fallback used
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
                    findSave(game, readData = true)?.data?.takeIf { it.isNotEmpty() }
                }
            // NeoBandit: a save that couldn't be read must stop the game from loading: starting with
            // no save would later overwrite the real one.
            result.getOrThrow()
        }

    /**
     * Writes [game]'s battery save. NeoBandit: an unchanged save isn't written again, and the current
     * save is kept as a backup ("<name>.srm.bak1", up to two) when [keepBackup] is true (a game session's first write)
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
                // NeoBandit: with too little room nothing is written: the old save stays as it is.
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

    /** Keeps [data] as "<name>.bak1", older backups moving down a place (up to two). */
    private fun keepBackup(
        folder: ExternalSavesStorage.SaveFolder,
        fileName: String,
        data: ByteArray,
    ) {
        val names = folder.lastModifiedTimes().keys
        val newest = backupName(fileName, 1)
        // Nothing new to keep: the newest backup already holds it.
        if (newest in names && folder.read(newest)?.data?.contentEquals(data) == true) return
        for (operation in NativeSaves.saveBackupPlan(fileName, names)) {
            when (operation) {
                is NativeSaves.Operation.Delete -> folder.delete(operation.name)
                is NativeSaves.Operation.Move -> folder.move(operation.from, operation.to)
            }
        }
        folder.write(newest, data)
    }

    private fun keepFallbackBackup(
        fileName: String,
        data: ByteArray,
    ) {
        val newest = getFallbackFile(backupName(fileName, 1))
        if (newest.exists() && newest.readBytesAtomic().contentEquals(data)) return
        val names = directoriesManager.getSavesDirectory().list()?.toSet() ?: emptySet()
        for (operation in NativeSaves.saveBackupPlan(fileName, names)) {
            when (operation) {
                is NativeSaves.Operation.Delete -> {
                    getFallbackFile(operation.name).delete()
                }

                is NativeSaves.Operation.Move -> {
                    val from = getFallbackFile(operation.from)
                    val to = getFallbackFile(operation.to)
                    if (!from.renameTo(to)) {
                        to.writeBytesAtomic(from.readBytesAtomic())
                        from.delete()
                    }
                }
            }
        }
        newest.writeBytesAtomic(data)
    }

    /** "Game.srm.bak1" (newest) and ".bak2"; import backups are ".backup1"... */
    private fun backupName(
        fileName: String,
        index: Int,
    ) = NativeSaves.backupName(fileName, index)

    /** Kept when it has progress, and it's a session's first write or the new save is blank. */
    private fun shouldKeepBackup(
        current: ByteArray,
        new: ByteArray,
        keepBackup: Boolean,
    ): Boolean = NativeSaves.shouldKeepSaveBackup(current, new, keepBackup)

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
        val savName = NativeSaves.savName(game.fileName)
        val fallbackFile = getFallbackFile(fileName)

        // NeoBandit: read errors are thrown, not treated as "no save" (see getSaveRAM).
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
            // the folder's copy is clearly newer. NeoCD writes one too, the same as the folder's.
            val data = file.readBytesAtomic()
            val isSame = folderTime != null && folder.read(file.name)?.data?.contentEquals(data) == true
            if (!isSame && NativeSaves.fallbackWins(folderTime, file.lastModified())) {
                // NeoBandit: the app copy may come from a session played while the folder couldn't be
                // reached: keep the folder's copy as "<name>.backupN" rather than losing it.
                if (folderTime != null) folder.backup(file.name)
                folder.write(file.name, data)
            }
        }
        file.delete()
    }

    private fun getFallbackFile(fileName: String): File = File(directoriesManager.getSavesDirectory(), fileName)

    /** This name should make it compatible with RetroArch so that users can freely sync saves across the two application. */
    private fun getSaveRAMFileName(game: Game) = NativeSaves.saveRamName(game.fileName)

    companion object {
        private const val FILE_ACCESS_RETRIES = 3
        val SYNC_TOLERANCE_MS: Long get() = NativeSaves.syncToleranceMs
    }
}
