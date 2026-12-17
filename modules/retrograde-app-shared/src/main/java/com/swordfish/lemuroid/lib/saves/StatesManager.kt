package com.swordfish.lemuroid.lib.saves

import com.swordfish.lemuroid.common.kotlin.readBytesAtomic
import com.swordfish.lemuroid.common.kotlin.readBytesUncompressedAtomic
import com.swordfish.lemuroid.common.kotlin.readTextAtomic
import com.swordfish.lemuroid.common.kotlin.runCatchingWithRetry
import com.swordfish.lemuroid.common.kotlin.writeBytesAtomic
import com.swordfish.lemuroid.common.kotlin.writeBytesCompressedAtomic
import com.swordfish.lemuroid.common.kotlin.writeTextAtomic
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.lemuroid.lib.storage.LowStorage
import com.swordfish.lemuroid.lib.storage.NoStorageException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import kotlinx.serialization.json.Json
import timber.log.Timber
import java.io.File

/**
 * Save states (resume point and slots). Like battery saves they live only in the SAVES folder:
 * Lemuroid-S/states/<system> or the ROMs folder. App storage (states/<core>) is a fallback used
 * while that folder can't be reached; anything left there moves into the folder on the next access.
 */
class StatesManager(
    private val directoriesManager: DirectoriesManager,
    private val externalSavesStorage: ExternalSavesStorage? = null,
) {
    suspend fun getSlotSave(
        game: Game,
        coreID: CoreID,
        index: Int,
    ): SaveState? =
        withContext(Dispatchers.IO) {
            assert(index in 0 until MAX_STATES)
            getSaveState(game, getSlotSaveFileName(game, index), coreID.coreName)
        }

    suspend fun setSlotSave(
        game: Game,
        saveState: SaveState,
        coreID: CoreID,
        index: Int,
    ) = withContext(Dispatchers.IO) {
        assert(index in 0 until MAX_STATES)
        setSaveState(game, getSlotSaveFileName(game, index), coreID.coreName, saveState)
    }

    suspend fun getAutoSaveInfo(
        game: Game,
        coreID: CoreID,
    ): SaveInfo =
        withContext(Dispatchers.IO) {
            stateInfos(game, coreID.coreName, listOf(getAutoSaveFileName(game))).first()
        }

    /**
     * The Autosave slot's state. Lemuroid-S: when it's damaged or can't be read, its newest backup
     * that can be read is used instead; the first error is thrown if none can.
     */
    suspend fun getAutoSave(
        game: Game,
        coreID: CoreID,
    ): SaveState? = readAutoSave(game, coreID).state

    /**
     * Lemuroid-S: the autosave as [getAutoSave] finds it, with where it came from: [backupIndex] is
     * set when a backup stood in, and [mainError] is why the autosave itself couldn't be used.
     */
    data class AutoSaveRead(
        val state: SaveState?,
        val backupIndex: Int? = null,
        val mainError: Throwable? = null,
    )

    suspend fun readAutoSave(
        game: Game,
        coreID: CoreID,
    ): AutoSaveRead =
        withContext(Dispatchers.IO) {
            val name = getAutoSaveFileName(game)
            val main = runCatching { getSaveState(game, name, coreID.coreName) }
            // No autosave but a backup: the app stopped between keeping the backup and writing the
            // new autosave.
            main.getOrNull()?.let { return@withContext AutoSaveRead(it) }
            if (main.isFailure) Timber.w(main.exceptionOrNull(), "Autosave of ${game.title} can't be used")
            (1..MAX_AUTOSAVE_BACKUPS).firstNotNullOfOrNull { index ->
                runCatching { getSaveState(game, backupName(name, index), coreID.coreName) }
                    .getOrNull()
                    ?.let { AutoSaveRead(it, index, main.exceptionOrNull()) }
            } ?: AutoSaveRead(main.getOrThrow())
        }

    /** Lemuroid-S: the [index]th previous autosave (1 = newest), kept as the autosave was replaced. */
    suspend fun getAutoSaveBackup(
        game: Game,
        coreID: CoreID,
        index: Int,
    ): SaveState? =
        withContext(Dispatchers.IO) {
            getSaveState(game, backupName(getAutoSaveFileName(game), index), coreID.coreName)
        }

    /** Lemuroid-S: info on each autosave backup, newest first. */
    suspend fun getAutoSaveBackupsInfo(
        game: Game,
        coreID: CoreID,
    ): List<SaveInfo> =
        withContext(Dispatchers.IO) {
            val name = getAutoSaveFileName(game)
            stateInfos(game, coreID.coreName, (1..MAX_AUTOSAVE_BACKUPS).map { backupName(name, it) })
        }

    /**
     * Writes the Autosave slot. With [keepBackup] (a game session's first autosave), the current
     * autosave becomes the newest backup, if it's a sound state: a damaged one never pushes out a
     * good backup.
     */
    suspend fun setAutoSave(
        game: Game,
        coreID: CoreID,
        saveState: SaveState,
        keepBackup: Boolean = false,
    ) = withContext(Dispatchers.IO) {
        val name = getAutoSaveFileName(game)
        // Lemuroid-S: no backup is made when the folder is nearly full: the new autosave would then
        // go to app storage while the folder's autosave had already become a backup.
        if (keepBackup && hasRoomInFolder(game, coreID.coreName, saveState.state.size.toLong())) {
            runCatching { keepBackup(game, name, coreID.coreName) }
                .onFailure { Timber.w(it, "Could not keep the previous autosave of ${game.title}") }
        }
        setSaveState(game, name, coreID.coreName, saveState)
    }

    private fun hasRoomInFolder(
        game: Game,
        coreName: String,
        bytes: Long,
    ): Boolean {
        val free = runCatching { openFolder(game, coreName)?.freeBytes() }.getOrNull() ?: return true
        return free >= bytes + LowStorage.SAVE_MARGIN_BYTES
    }

    /**
     * Turns state [fileName] (and its metadata) into backup 1, older backups moving down a place.
     * Small states keep more backups than large ones (see [backupsToKeep]). Files are moved
     * (renamed), not copied: states can be tens of MB. Until the new state is written only the
     * backups exist, and [getAutoSave] uses the newest.
     */
    private fun keepBackup(
        game: Game,
        fileName: String,
        coreName: String,
    ) {
        val folder = openFolder(game, coreName)
        if (folder != null) {
            // The size decides first: a large state (up to hundreds of MB) is never read just for this.
            val keep = backupsToKeep(folder.sizeOf(fileName) ?: return)
            if (keep == 0) return
            val data = folder.read(fileName)?.data ?: return
            if (!isSoundState(data)) return
            val names = folder.lastModifiedTimes().keys
            val files = listOf(fileName) + (1..MAX_AUTOSAVE_BACKUPS).map { backupName(fileName, it) }
            // Moving onto an existing name would give "name (1)": the ones pushed out go first.
            for (index in keep..MAX_AUTOSAVE_BACKUPS) {
                val name = files[index]
                if (name in names) folder.delete(name)
                if (metadataName(name) in names) folder.delete(metadataName(name))
            }
            for (index in keep - 1 downTo 0) {
                val from = files[index]
                val to = files[index + 1]
                if (from in names) folder.move(from, to)
                if (metadataName(from) in names) folder.move(metadataName(from), metadataName(to))
            }
            return
        }
        val file = getFallbackStateFile(fileName, coreName)
        if (!file.exists()) return
        val keep = backupsToKeep(file.length())
        if (keep == 0) return
        if (!isSoundState(file.readBytesAtomic())) return
        val files = listOf(fileName) + (1..MAX_AUTOSAVE_BACKUPS).map { backupName(fileName, it) }
        for (index in keep..MAX_AUTOSAVE_BACKUPS) {
            getFallbackStateFile(files[index], coreName).delete()
            getFallbackStateFile(metadataName(files[index]), coreName).delete()
        }
        for (index in keep - 1 downTo 0) {
            moveFile(getFallbackStateFile(files[index], coreName), getFallbackStateFile(files[index + 1], coreName))
            moveFile(
                getFallbackStateFile(metadataName(files[index]), coreName),
                getFallbackStateFile(metadataName(files[index + 1]), coreName),
            )
        }
    }

    /**
     * Lemuroid-S: 5 backups of states up to 1 MB (most systems), 2 up to 5 MB, 1 up to 20 MB and
     * none of larger ones (PSP, 3DS...). Backups made while a state was smaller are left as they are.
     */
    private fun backupsToKeep(stateFileSize: Long): Int =
        when {
            stateFileSize <= SMALL_STATE_BYTES -> MAX_AUTOSAVE_BACKUPS
            stateFileSize <= MEDIUM_STATE_BYTES -> MEDIUM_STATE_BACKUPS
            stateFileSize <= LARGE_STATE_BYTES -> 1
            else -> 0
        }

    private fun moveFile(
        from: File,
        to: File,
    ) {
        to.delete()
        if (!from.exists()) return
        if (!from.renameTo(to)) {
            to.writeBytesAtomic(from.readBytesAtomic())
            from.delete()
        }
    }

    private fun isSoundState(data: ByteArray): Boolean =
        data.isNotEmpty() && runCatching { RetroArchStates.decode(data) }.getOrNull()?.isNotEmpty() == true

    suspend fun getSavedSlotsInfo(
        game: Game,
        coreID: CoreID,
    ): List<SaveInfo> =
        withContext(Dispatchers.IO) {
            stateInfos(game, coreID.coreName, (0 until MAX_STATES).map { getSlotSaveFileName(game, it) })
        }

    /**
     * Lemuroid-S: names of [game]'s system's state files (Lemuroid-S folder and app storage), or null when
     * the folder can't be read, so nothing is judged missing by mistake.
     */
    fun stateFileNames(
        game: Game,
        coreName: String,
    ): Set<String>? {
        val storage = externalSavesStorage ?: return null
        val folder = ExternalSavesStorage.safely("open states") { storage.statesFolder(game, coreName) } ?: return null
        val names = ExternalSavesStorage.safely("list states") { folder.lastModifiedTimes().keys } ?: return null
        val fallback = File(directoriesManager.getStatesDirectory(), coreName).list()?.toSet() ?: emptySet()
        return names + fallback
    }

    /** Lemuroid-S: state file name of a slot, as previews number them (0 = Autosave, 1.. = slots). */
    fun stateFileNameForPreviewSlot(
        game: Game,
        previewSlot: Int,
    ): String = if (previewSlot == 0) getAutoSaveFileName(game) else getSlotSaveFileName(game, previewSlot - 1)

    /** Moves [game]'s states from app storage into the SAVES folder, if any are left there. */
    suspend fun moveFallbackToFolder(
        game: Game,
        coreName: String,
    ) = withContext(Dispatchers.IO) {
        openFolder(game, coreName)
        Unit
    }

    /**
     * [game]'s states folder, ready to use: states left in app storage have been moved in, and
     * imported RetroArch states converted. Null if the folder can't be reached.
     */
    private fun openFolder(
        game: Game,
        coreName: String,
    ): ExternalSavesStorage.SaveFolder? {
        val storage = externalSavesStorage ?: return null
        val folder = ExternalSavesStorage.safely("open states") { storage.statesFolder(game, coreName) } ?: return null
        ExternalSavesStorage.safely("move states") { moveFallbackStates(game, coreName, folder) }
        ExternalSavesStorage.safely("convert states") {
            storage.importedStatesFolder()?.let { copyImportedRetroArchStates(game, it, folder) }
        }
        return folder
    }

    private fun stateInfos(
        game: Game,
        coreName: String,
        fileNames: List<String>,
    ): List<SaveInfo> {
        val folderTimes =
            openFolder(game, coreName)?.let { folder ->
                ExternalSavesStorage.safely("list states") { folder.lastModifiedTimes() }
            } ?: emptyMap()
        return fileNames.map { name ->
            val folderTime = folderTimes[name]
            val fallbackFile = getFallbackStateFile(name, coreName)
            when {
                folderTime != null -> SaveInfo(true, folderTime)
                fallbackFile.exists() && fallbackFile.length() > 0 -> SaveInfo(true, fallbackFile.lastModified())
                else -> SaveInfo(false, 0)
            }
        }
    }

    private suspend fun getSaveState(
        game: Game,
        fileName: String,
        coreName: String,
    ): SaveState? {
        val folder = openFolder(game, coreName)
        val fromFolder =
            folder?.let {
                ExternalSavesStorage.orThrow {
                    val state = it.read(fileName)?.data ?: return@orThrow null
                    // Lemuroid-S: a damaged state is an error (its backup can be tried), not "no state".
                    if (state.isEmpty()) throw CorruptStateException("$fileName is empty")
                    val raw =
                        runCatching { RetroArchStates.decode(state) }.getOrNull()?.takeIf { raw -> raw.isNotEmpty() }
                            ?: throw CorruptStateException("$fileName is damaged")
                    // A state from RetroArch has no metadata file: assume it fits the current core.
                    val metadata =
                        it.read(metadataName(fileName))?.data?.let { data -> decodeMetadata(data) }
                            ?: SaveState.Metadata(0, statesVersion(game, coreName), coreName)
                    // States are kept per system: one made by another core (e.g. after switching the
                    // system's core) can't be loaded by this one, and some cores crash trying.
                    if (metadata.coreName != null && metadata.coreName != coreName) return@orThrow null
                    SaveState(raw, metadata)
                }
            }
        if (fromFolder != null) return fromFolder

        // Lemuroid-S: an unreadable state is an error, not "no state" (the autosave would be replaced).
        return runCatchingWithRetry(FILE_ACCESS_RETRIES) {
            val stateFile = getFallbackStateFile(fileName, coreName)
            if (!stateFile.exists()) return@runCatchingWithRetry null
            val metadataFile = getFallbackStateFile(metadataName(fileName), coreName)
            val metadata = if (metadataFile.exists()) metadataFile.readTextAtomic().toByteArray() else null
            val raw =
                runCatching { stateFile.readBytesUncompressedAtomic() }
                    .getOrElse { e ->
                        if (e is java.io.EOFException ||
                            e is java.util.zip.ZipException
                        ) {
                            null
                        } else {
                            throw e
                        }
                    }?.takeIf { it.isNotEmpty() }
                    ?: throw CorruptStateException("${stateFile.name} is damaged")
            SaveState(raw, decodeMetadata(metadata))
        }.getOrThrow()
    }

    private suspend fun setSaveState(
        game: Game,
        fileName: String,
        coreName: String,
        saveState: SaveState,
    ) {
        val metadata = saveState.metadata.copy(coreName = coreName)
        val savedToFolder =
            openFolder(game, coreName)?.let { folder ->
                ExternalSavesStorage.safely("write state") {
                    writeToFolder(folder, fileName, saveState.state, metadata)
                    true
                }
            } == true

        val stateFile = getFallbackStateFile(fileName, coreName)
        val metadataFile = getFallbackStateFile(metadataName(fileName), coreName)
        if (savedToFolder) {
            stateFile.delete()
            metadataFile.delete()
            return
        }
        // Lemuroid-S: with too little room nothing is written: the old state stays as it is.
        if (!LowStorage.hasRoomForSave(stateFile.parentFile ?: stateFile, saveState.state.size.toLong())) {
            throw NoStorageException("No room to write ${stateFile.name}")
        }
        runCatchingWithRetry(FILE_ACCESS_RETRIES) {
            stateFile.parentFile?.mkdirs()
            stateFile.writeBytesCompressedAtomic(saveState.state)
            metadataFile.writeTextAtomic(encodeMetadata(metadata))
        }
    }

    /** Writes a state (compressed in RetroArch's rzip format, so RetroArch can load it) and its metadata. */
    private fun writeToFolder(
        folder: ExternalSavesStorage.SaveFolder,
        fileName: String,
        state: ByteArray,
        metadata: SaveState.Metadata,
    ) {
        folder.write(fileName, RetroArchStates.encodeRzip(state))
        folder.write(metadataName(fileName), encodeMetadata(metadata).toByteArray())
    }

    private fun decodeMetadata(data: ByteArray?): SaveState.Metadata {
        if (data == null) return SaveState.Metadata()
        return runCatching {
            Json.Default.decodeFromString(SaveState.Metadata.serializer(), data.decodeToString())
        }.getOrDefault(SaveState.Metadata())
    }

    private fun encodeMetadata(metadata: SaveState.Metadata): String =
        Json.encodeToString(SaveState.Metadata.serializer(), metadata)

    private fun metadataName(stateFileName: String) = "$stateFileName.metadata"

    private fun getFallbackStateFile(
        fileName: String,
        coreName: String,
    ): File = File(File(directoriesManager.getStatesDirectory(), coreName), fileName)

    /**
     * Moves [game]'s states left in app storage into [folder] (unless the folder's copy is clearly newer),
     * then deletes them from app storage.
     */
    private fun moveFallbackStates(
        game: Game,
        coreName: String,
        folder: ExternalSavesStorage.SaveFolder,
    ) {
        val states =
            listOf(getAutoSaveFileName(game)) +
                (1..MAX_AUTOSAVE_BACKUPS).map { backupName(getAutoSaveFileName(game), it) } +
                (0 until MAX_STATES).map { getSlotSaveFileName(game, it) }
        val folderTimes by lazy { folder.lastModifiedTimes() }
        for (name in states) {
            val file = getFallbackStateFile(name, coreName)
            val metadataFile = getFallbackStateFile(metadataName(name), coreName)
            if (!file.exists() && !metadataFile.exists()) continue
            val folderTime = folderTimes[name]
            // The copy in app storage exists because a write to the folder failed: it wins unless the
            // folder's copy is clearly newer. A state and its metadata move together, and the state is
            // written in the folder's format (RetroArch's rzip).
            if (file.length() > 0 &&
                (folderTime == null || folderTime <= file.lastModified() + SavesManager.SYNC_TOLERANCE_MS)
            ) {
                val raw = RetroArchStates.decode(file.readBytesAtomic())
                if (raw != null) {
                    val metadata =
                        metadataFile.takeIf { it.exists() }?.readBytesAtomic()?.let { decodeMetadata(it) }
                            ?: SaveState.Metadata(0, statesVersion(game, coreName), coreName)
                    writeToFolder(folder, name, raw, metadata)
                }
            }
            file.delete()
            metadataFile.delete()
        }
    }

    /**
     * States imported from RetroArch already have the names Lemuroid-S uses ("Game.state.auto",
     * "Game.state1"...). Imported ones waiting in [source] are copied into [target] unless the
     * Lemuroid-S state is as new. They're read as they are (RetroArch's formats are understood).
     */
    private fun copyImportedRetroArchStates(
        game: Game,
        source: ExternalSavesStorage.SaveFolder,
        target: ExternalSavesStorage.SaveFolder,
    ) {
        val names = listOf(getAutoSaveFileName(game)) + (0 until MAX_STATES).map { getSlotSaveFileName(game, it) }
        val sourceTimes = source.lastModifiedTimes()
        if (names.none { it in sourceTimes }) return
        val targetTimes = target.lastModifiedTimes()
        for (name in names) {
            val sourceTime = sourceTimes[name] ?: continue
            val targetTime = targetTimes[name]
            if (targetTime != null && isCurrent(targetTime, sourceTime)) continue
            val external = source.read(name) ?: continue
            target.write(name, external.data)
            // The info file of the state it replaces (disk, state version) doesn't fit it.
            target.delete(metadataName(name))
        }
    }

    /** True if a file dated [time] is at least as new as one dated [otherTime]. */
    private fun isCurrent(
        time: Long,
        otherTime: Long,
    ): Boolean = time + SavesManager.SYNC_TOLERANCE_MS >= otherTime

    private fun statesVersion(
        game: Game,
        coreName: String,
    ): Int {
        val system = runCatching { GameSystem.findById(game.systemId) }.getOrNull() ?: return 0
        return system.systemCoreConfigs.firstOrNull { it.coreID.coreName == coreName }?.statesVersion ?: 0
    }

    // Lemuroid-S: RetroArch's state names, so states can be shared with RetroArch:
    // the Autosave slot is RetroArch's auto state, slots 1-4 are its slots 1-4.
    private fun romName(game: Game) = game.fileName.substringBeforeLast(".")

    private fun getAutoSaveFileName(game: Game) = "${romName(game)}.state.auto"

    /** Lemuroid-S: "Game.state.auto.bak1" (newest) to ".bak5" (import backups are ".backup1"...). */
    private fun backupName(
        fileName: String,
        index: Int,
    ) = "$fileName$AUTO_BACKUP_SUFFIX$index"

    private fun getSlotSaveFileName(
        game: Game,
        index: Int,
    ) = "${romName(game)}.state${index + 1}"

    companion object {
        // Lemuroid-S: 8 slots (4 before): with the autosave, they fit on a phone screen without scrolling.
        const val MAX_STATES = 8

        /** Lemuroid-S: automatic backups of the autosave, newest first ("<name>.bak1"...). */
        const val MAX_AUTOSAVE_BACKUPS = 5
        const val AUTO_BACKUP_SUFFIX = ".bak"
        private const val MEDIUM_STATE_BACKUPS = 2
        private const val SMALL_STATE_BYTES = 1L * 1024 * 1024
        private const val MEDIUM_STATE_BYTES = 5L * 1024 * 1024
        private const val LARGE_STATE_BYTES = 20L * 1024 * 1024
        private const val FILE_ACCESS_RETRIES = 3
    }
}
