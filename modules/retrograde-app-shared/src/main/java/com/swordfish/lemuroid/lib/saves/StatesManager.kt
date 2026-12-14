package com.swordfish.lemuroid.lib.saves

import com.swordfish.lemuroid.common.kotlin.readBytesAtomic
import com.swordfish.lemuroid.common.kotlin.readBytesUncompressedAtomic
import com.swordfish.lemuroid.common.kotlin.readTextAtomic
import com.swordfish.lemuroid.common.kotlin.runCatchingWithRetry
import com.swordfish.lemuroid.common.kotlin.writeBytesCompressedAtomic
import com.swordfish.lemuroid.common.kotlin.writeTextAtomic
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import kotlinx.serialization.json.Json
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

    suspend fun getAutoSave(
        game: Game,
        coreID: CoreID,
    ) = withContext(Dispatchers.IO) {
        getSaveState(game, getAutoSaveFileName(game), coreID.coreName)
    }

    suspend fun setAutoSave(
        game: Game,
        coreID: CoreID,
        saveState: SaveState,
    ) = withContext(Dispatchers.IO) {
        setSaveState(game, getAutoSaveFileName(game), coreID.coreName, saveState)
    }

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
                    val state = it.read(fileName)?.data?.takeIf { data -> data.isNotEmpty() } ?: return@orThrow null
                    val raw = RetroArchStates.decode(state) ?: return@orThrow null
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
            SaveState(stateFile.readBytesUncompressedAtomic(), decodeMetadata(metadata))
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
        val states = (listOf(getAutoSaveFileName(game)) + (0 until MAX_STATES).map { getSlotSaveFileName(game, it) })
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

    private fun getSlotSaveFileName(
        game: Game,
        index: Int,
    ) = "${romName(game)}.state${index + 1}"

    companion object {
        // Lemuroid-S: 8 slots (4 before): with the autosave, they fit on a phone screen without scrolling.
        const val MAX_STATES = 8
        private const val FILE_ACCESS_RETRIES = 3
    }
}
