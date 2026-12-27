package com.swordfish.lemuroid.lib.nativelib

import com.swordfish.lemuroid.lib.saves.SaveState

/**
 * NeoBandit: rules for battery saves, save states and core saves, in shared C++
 * (native/shared/src/saves). The files are read and written here; these decide names, backups,
 * which copy wins, and the state file formats.
 */
object NativeSaves {
    init {
        SharedNative.load()
    }

    private val constants by lazy { nativeConstants() }

    val maxStates: Int get() = constants[0]
    val maxAutosaveBackups: Int get() = constants[1]
    val failuresBeforeBackup: Int get() = constants[2]
    val syncToleranceMs: Long by lazy { nativeSyncToleranceMs() }

    fun saveRamName(romFileName: String): String = nativeFileName(0, romFileName, 0)

    fun savName(romFileName: String): String = nativeFileName(1, romFileName, 0)

    fun autoSaveName(romFileName: String): String = nativeFileName(2, romFileName, 0)

    fun slotName(
        romFileName: String,
        slot: Int,
    ): String = nativeFileName(3, romFileName, slot)

    fun previewSlotName(
        romFileName: String,
        previewSlot: Int,
    ): String = nativeFileName(4, romFileName, previewSlot)

    fun backupName(
        fileName: String,
        index: Int,
    ): String = nativeBackupName(fileName, index)

    fun metadataName(stateFileName: String): String = nativeMetadataName(stateFileName)

    /** The autosave, its backups and the slots. */
    fun allStateNames(romFileName: String): List<String> = nativeStateNames(romFileName, false).toList()

    /** The autosave and the slots. */
    fun retroArchStateNames(romFileName: String): List<String> = nativeStateNames(romFileName, true).toList()

    fun stateStem(fileName: String): String? = nativeStateStem(fileName)

    fun backupsToKeep(stateFileSize: Long): Int = nativeBackupsToKeep(stateFileSize)

    /** A file operation of a backup plan. */
    sealed class Operation {
        data class Delete(
            val name: String,
        ) : Operation()

        data class Move(
            val from: String,
            val to: String,
        ) : Operation()
    }

    fun stateBackupPlan(
        fileName: String,
        keep: Int,
        existing: Set<String>,
    ): List<Operation> = decodePlan(nativeStateBackupPlan(fileName, keep, existing.toTypedArray()))

    fun saveBackupPlan(
        fileName: String,
        existing: Set<String>,
    ): List<Operation> = decodePlan(nativeSaveBackupPlan(fileName, existing.toTypedArray()))

    private fun decodePlan(flat: Array<String?>): List<Operation> =
        flat.toList().chunked(3).map { (kind, from, to) ->
            if (kind == "delete") Operation.Delete(from!!) else Operation.Move(from!!, to!!)
        }

    fun shouldKeepSaveBackup(
        current: ByteArray,
        next: ByteArray,
        keepBackup: Boolean,
    ): Boolean = nativeShouldKeepSaveBackup(current, next, keepBackup)

    /** True if a copy in app storage goes into the folder (unless the folder's is clearly newer). */
    fun fallbackWins(
        folderTime: Long?,
        fallbackTime: Long,
    ): Boolean = nativeFallbackWins(folderTime != null, folderTime ?: 0, fallbackTime)

    /** True if a file dated [time] is at least as new as one dated [otherTime]. */
    fun isCurrent(
        time: Long,
        otherTime: Long,
    ): Boolean = nativeIsCurrent(time, otherTime)

    /** Autosave backup to start from (1 = newest; 0: none left), or null for the autosave. */
    fun backupToUse(failedStarts: Int): Int? = nativeBackupToUse(failedStarts).takeIf { it >= 0 }

    fun encodeMetadata(metadata: SaveState.Metadata): String =
        nativeEncodeMetadata(metadata.diskIndex, metadata.version, metadata.coreName, metadata.saveCrc)

    fun decodeMetadata(json: String): SaveState.Metadata {
        val (diskIndex, version, coreName, saveCrc) = nativeDecodeMetadata(json)
        return SaveState.Metadata(diskIndex!!.toInt(), version!!.toInt(), coreName, saveCrc)
    }

    /** What tells one battery save from another in an autosave's metadata. */
    fun saveCrc(save: ByteArray): String = nativeSaveCrc(save)

    /** Whether the game's own [save] is used instead of the autosave (see saves.h). */
    fun saveReplacesAutoSave(
        autoSaveCrc: String?,
        save: ByteArray,
        saveTime: Long,
        autoSaveTime: Long,
    ): Boolean = nativeSaveReplacesAutoSave(autoSaveCrc, save, saveTime, autoSaveTime)

    /** A core's state in RetroArch's rzip format. */
    fun encodeRzip(state: ByteArray): ByteArray = nativeEncodeRzip(state) ?: error("Could not compress state")

    /** The core's state in a state file (rzip, RASTATE, gzip or raw), or null if it's damaged. */
    fun decodeState(data: ByteArray): ByteArray? = nativeDecodeState(data)

    fun isSoundState(data: ByteArray): Boolean = nativeIsSoundState(data)

    /** Inside saves/ in the NeoBandit folder, where a core writes its own files; null: app storage. */
    fun coreSavesInMainFolder(coreId: String): List<String>? =
        nativeCoreSavesInMainFolder(coreId)?.let { folder -> if (folder.isEmpty()) emptyList() else folder.split('/') }

    /** The core's shader cache: the option that turns it on, and its folder in the saves folder. */
    fun shaderCache(coreId: String): Pair<String, String>? = nativeShaderCache(coreId)?.let { it[0] to it[1] }

    fun ownedRoot(coreId: String): String? = nativeOwnedRoot(coreId)

    fun inScope(
        path: String,
        owned: String?,
    ): Boolean = nativeInScope(path, owned)

    fun isCoreSaveFolder(path: String): Boolean = nativeIsCoreSaveFolder(path)

    fun isCoreSave(
        path: String,
        size: Long,
    ): Boolean = nativeIsCoreSave(path, size)

    fun isFileOrBackup(
        name: String,
        file: String,
    ): Boolean = nativeIsFileOrBackup(name, file)

    fun coreBackupsToKeep(size: Long): Int = nativeCoreBackupsToKeep(size)

    val coreSaveMaxBytes: Long by lazy { nativeCoreSaveMaxBytes() }
    val coreSavesBackupFolder: String by lazy { nativeCoreSavesBackupFolder() }

    /** What a file from another emulator is; null for those that can't be used. */
    enum class ImportKind { BATTERY, STATE }

    fun importKind(fileName: String): ImportKind? = ImportKind.entries.getOrNull(nativeImportKind(fileName))

    /** The folders with the saves inside an emulator's main folder. */
    fun isSavesFolder(name: String): Boolean = nativeIsSavesFolder(name)

    /** "Game.state.auto" -> "Game"; "Game.gba.slot1.metadata" -> "Game.gba". */
    fun importStem(fileName: String): String = nativeImportStem(fileName)

    /** The console's folder, from the folder the file is in or the ROM's extension in its name. */
    fun importSystem(
        folderName: String,
        fileName: String,
    ): String? = nativeImportSystem(folderName, fileName)

    /** The name here: the ROM's (null: the file's own) with RetroArch's endings. */
    fun importedName(
        fileName: String,
        romFileName: String?,
    ): String = nativeImportedName(fileName, romFileName)

    /** A game a save may belong to; [system] is its console's folder. */
    data class ImportGame(
        val romFileName: String,
        val title: String,
        val system: String,
    )

    /** The game (its place in [games]) of each save, given by its stem and its console's folder; null: none. */
    fun matchSaves(
        saves: List<Pair<String, String?>>,
        games: List<ImportGame>,
    ): List<Int?> =
        nativeMatchSaves(
            saves.map { it.first }.toTypedArray(),
            saves.map { it.second }.toTypedArray(),
            games.map { it.romFileName }.toTypedArray(),
            games.map { it.title }.toTypedArray(),
            games.map { it.system }.toTypedArray(),
        ).map { index -> index.takeIf { it >= 0 } }

    @JvmStatic private external fun nativeConstants(): IntArray

    @JvmStatic private external fun nativeSyncToleranceMs(): Long

    @JvmStatic private external fun nativeFileName(
        kind: Int,
        romFileName: String,
        slot: Int,
    ): String

    @JvmStatic private external fun nativeBackupName(
        fileName: String,
        index: Int,
    ): String

    @JvmStatic private external fun nativeMetadataName(fileName: String): String

    @JvmStatic private external fun nativeStateNames(
        romFileName: String,
        retroArchOnly: Boolean,
    ): Array<String>

    @JvmStatic private external fun nativeStateStem(fileName: String): String?

    @JvmStatic private external fun nativeBackupsToKeep(size: Long): Int

    @JvmStatic private external fun nativeStateBackupPlan(
        fileName: String,
        keep: Int,
        existing: Array<String>,
    ): Array<String?>

    @JvmStatic private external fun nativeSaveBackupPlan(
        fileName: String,
        existing: Array<String>,
    ): Array<String?>

    @JvmStatic private external fun nativeShouldKeepSaveBackup(
        current: ByteArray,
        next: ByteArray,
        keepBackup: Boolean,
    ): Boolean

    @JvmStatic private external fun nativeFallbackWins(
        hasFolderTime: Boolean,
        folderTime: Long,
        fallbackTime: Long,
    ): Boolean

    @JvmStatic private external fun nativeIsCurrent(
        time: Long,
        otherTime: Long,
    ): Boolean

    @JvmStatic private external fun nativeBackupToUse(failedStarts: Int): Int

    @JvmStatic private external fun nativeEncodeMetadata(
        diskIndex: Int,
        version: Int,
        coreName: String?,
        saveCrc: String?,
    ): String

    @JvmStatic private external fun nativeSaveCrc(save: ByteArray): String

    @JvmStatic private external fun nativeSaveReplacesAutoSave(
        autoSaveCrc: String?,
        save: ByteArray,
        saveTime: Long,
        autoSaveTime: Long,
    ): Boolean

    @JvmStatic private external fun nativeDecodeMetadata(json: String): Array<String?>

    @JvmStatic private external fun nativeEncodeRzip(state: ByteArray): ByteArray?

    @JvmStatic private external fun nativeDecodeState(data: ByteArray): ByteArray?

    @JvmStatic private external fun nativeIsSoundState(data: ByteArray): Boolean

    @JvmStatic private external fun nativeCoreSavesInMainFolder(coreId: String): String?

    @JvmStatic private external fun nativeShaderCache(coreId: String): Array<String>?

    @JvmStatic private external fun nativeOwnedRoot(coreId: String): String?

    @JvmStatic private external fun nativeInScope(
        path: String,
        owned: String?,
    ): Boolean

    @JvmStatic private external fun nativeIsCoreSaveFolder(path: String): Boolean

    @JvmStatic private external fun nativeIsCoreSave(
        path: String,
        size: Long,
    ): Boolean

    @JvmStatic private external fun nativeIsFileOrBackup(
        name: String,
        file: String,
    ): Boolean

    @JvmStatic private external fun nativeCoreBackupsToKeep(size: Long): Int

    @JvmStatic private external fun nativeCoreSaveMaxBytes(): Long

    @JvmStatic private external fun nativeCoreSavesBackupFolder(): String

    @JvmStatic private external fun nativeImportKind(fileName: String): Int

    @JvmStatic private external fun nativeIsSavesFolder(name: String): Boolean

    @JvmStatic private external fun nativeImportStem(fileName: String): String

    @JvmStatic private external fun nativeImportSystem(
        folderName: String,
        fileName: String,
    ): String?

    @JvmStatic private external fun nativeImportedName(
        fileName: String,
        romFileName: String?,
    ): String

    @JvmStatic private external fun nativeMatchSaves(
        stems: Array<String>,
        systems: Array<String?>,
        romFileNames: Array<String>,
        titles: Array<String>,
        gameSystems: Array<String>,
    ): IntArray
}
