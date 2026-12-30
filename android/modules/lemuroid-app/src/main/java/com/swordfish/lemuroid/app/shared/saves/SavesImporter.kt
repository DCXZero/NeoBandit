package com.swordfish.lemuroid.app.shared.saves

import android.content.Context
import android.net.Uri
import android.provider.DocumentsContract
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import com.swordfish.lemuroid.lib.nativelib.NativeSaves
import com.swordfish.lemuroid.lib.nativelib.NativeSaves.ImportKind
import com.swordfish.lemuroid.lib.saves.ExternalSavesStorage
import com.swordfish.lemuroid.lib.saves.RetroArchStates
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.lemuroid.lib.storage.DocumentFolder
import com.swordfish.lemuroid.lib.storage.MainFolder
import com.swordfish.lemuroid.metadata.libretrodb.db.LibretroDBManager
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import timber.log.Timber
import java.io.File
import java.util.zip.ZipInputStream

/**
 * Import Saves: copies battery saves and save states from other emulators into NeoBandit's saves
 * and states folders (or the ROMs folder when saves are kept there), sorted into system folders.
 * Sources:
 *  - a folder: RetroArch's folder (its "saves" and "states"), a copy of Lemuroid's files folder
 *    ("saves", "states/<core>"), Pizza Boy's "save" folder, or any folder with saves
 *  - a ZIP file, e.g. Pizza Boy's "export saves"
 *
 * Saves are matched to the games in the library and renamed after their ROM. What each file
 * is, its game and its name are decided in shared C++ (native/shared/src/saves/importnames).
 * Otherwise the system comes from folder names (RetroArch / Lemuroid core folders, system folders),
 * the ROM extension in the name ("Game.gba.state"), or the game database bundled with the app
 * ("Pokemon - Emerald Version (USA, Europe)" -> gba). Unknown files go to the top folder, where
 * games still find them by name.
 *
 * Conversion happens here rather than when a game opens: RetroArch states are unpacked (rzip,
 * RASTATE), ".sav" saves become ".srm", GBA saves with extra data appended (Pizza Boy) are trimmed
 * to the 128 KB save, and other emulators' own state formats (Pizza Boy ".stat"), screenshots and
 * backups are skipped.
 */
class SavesImporter(
    private val appContext: Context,
    private val externalSavesStorage: ExternalSavesStorage,
    private val directoriesManager: DirectoriesManager,
    private val libretroDBManager: LibretroDBManager,
    private val retrogradeDb: RetrogradeDatabase,
) {
    data class Result(
        val saves: Int,
        val states: Int,
        /** Files not copied: in a format NeoBandit can't use, or older copies of a file imported in the same go. */
        val skipped: Int,
    )

    private class Counters {
        var saves = 0
        var states = 0
        var skipped = 0
    }

    private class SourceFile(
        val name: String,
        val lastModified: Long,
        val parentName: String,
        val isState: Boolean,
        val read: () -> ByteArray?,
    )

    private class Target(
        val folder: ExternalSavesStorage.SaveFolder,
    ) {
        /** Source dates of what this import wrote: two sources can map to one name (Game.srm and Game.sav). */
        val imported = mutableMapOf<String, Long>()
    }

    /** Imports from a picked folder (tree uri) or a picked ZIP file (document uri). Null if nothing usable. */
    suspend fun importFrom(
        uri: Uri,
        onProgress: (done: Int, all: Int) -> Unit,
    ): Result? =
        withContext(Dispatchers.IO) {
            if (externalSavesStorage.importedSavesFolder() == null) return@withContext null

            // ZIP entries are unpacked to a temporary folder rather than kept in memory.
            val unpackDir = File(appContext.cacheDir, "saves-import").apply { deleteRecursively() }
            try {
                importFiles(if (isZip(uri)) collectFromZip(uri, unpackDir) else collectFromFolder(uri), onProgress)
            } finally {
                unpackDir.deleteRecursively()
            }
        }

    private suspend fun importFiles(
        files: List<SourceFile>,
        onProgress: (done: Int, all: Int) -> Unit,
    ): Result? {
        if (files.isEmpty()) return null

        // Folder names and ROM extensions first; the game database only for what's left.
        val stems = files.map { NativeSaves.importStem(it.name) }
        val quickSystems = files.map { NativeSaves.importSystem(it.parentName, it.name) }
        val unplaced = stems.filterIndexed { i, _ -> quickSystems[i] == null }.toSet()
        val systemsByStem =
            runCatching { libretroDBManager.findSystemsByFileStem(unplaced) }
                .onFailure { Timber.w(it, "Game database lookup failed") }
                .getOrDefault(emptyMap())

        // NeoBandit: saves are matched to the games in the library, so they get the ROM's name
        // (other emulators often name them differently) and its console folder.
        val library = runCatching { retrogradeDb.gameDao().selectAll() }.getOrDefault(emptyList())
        val guessedSystems =
            stems.mapIndexed { i, stem ->
                quickSystems[i] ?: systemsByStem[stem]?.let { MainFolder.systemFolderName(it) }
            }
        val matches =
            NativeSaves.matchSaves(
                stems.zip(guessedSystems),
                library.map {
                    NativeSaves.ImportGame(it.fileName, it.title, MainFolder.systemFolderName(it.systemId))
                },
            )

        val counters = Counters()
        val targets = mutableMapOf<Pair<Boolean, String?>, Target?>()
        val targetFor = { isState: Boolean, system: String? ->
            targets.getOrPut(isState to system) {
                externalSavesStorage.importTargetFolder(isState, system)?.let { Target(it) }
            }
        }
        files.forEachIndexed { i, file ->
            onProgress(i, files.size)
            val game = matches[i]?.let { library[it] }
            val system = game?.let { MainFolder.systemFolderName(it.systemId) } ?: guessedSystems[i]
            val target = targetFor(file.isState, system) ?: return@forEachIndexed
            val targetName = NativeSaves.importedName(file.name, game?.fileName)
            copy(file, targetName, target, system, counters) { targetFor(true, system) }
        }
        return Result(counters.saves, counters.states, counters.skipped)
    }

    // region Sources

    private fun isZip(uri: Uri): Boolean {
        // NeoBandit: anything that isn't a picked folder (tree) is a file: the ZIP picker's result.
        // Some providers report ZIPs as application/octet-stream under an id without ".zip".
        return !android.provider.DocumentsContract.isTreeUri(uri)
    }

    private fun collectFromZip(
        uri: Uri,
        unpackDir: File,
    ): List<SourceFile> {
        val files = mutableListOf<SourceFile>()
        val stream = appContext.contentResolver.openInputStream(uri) ?: return files
        ZipInputStream(stream.buffered()).use { zip ->
            while (true) {
                val entry = zip.nextEntry ?: break
                if (entry.isDirectory) continue
                val path = entry.name.replace('\\', '/')
                val name = path.substringAfterLast('/')
                val kind = NativeSaves.importKind(name) ?: continue
                unpackDir.mkdirs()
                val unpacked = File(unpackDir, files.size.toString())
                unpacked.outputStream().use { zip.copyTo(it) }
                val parent = path.substringBeforeLast('/', "").substringAfterLast('/')
                files.add(SourceFile(name, entry.time, parent, kind == ImportKind.STATE) { unpacked.readBytes() })
            }
        }
        return files
    }

    private fun collectFromFolder(treeUri: Uri): List<SourceFile> {
        val picked =
            DocumentFolder(
                appContext.contentResolver,
                DocumentsContract.buildDocumentUriUsingTree(treeUri, DocumentsContract.getTreeDocumentId(treeUri)),
            )
        val files = mutableListOf<SourceFile>()
        val pickedName = MainFolder.displayName(appContext, picked.uri) ?: ""
        val saveFolders = picked.children().values.filter { it.isDirectory && NativeSaves.isSavesFolder(it.name) }

        if (saveFolders.isNotEmpty()) {
            // An emulator's main folder (RetroArch, Lemuroid copy...): only its saves/states folders.
            for (folder in saveFolders) {
                collect(
                    DocumentFolder(appContext.contentResolver, folder.uri),
                    folder.name,
                    files,
                    1,
                    intArrayOf(MAX_ENTRIES),
                )
            }
        } else {
            // Any other folder: searched a few levels deep, with a limit so big folders can't stall it.
            collect(picked, pickedName, files, 0, intArrayOf(MAX_ENTRIES))
        }
        return files
    }

    private fun collect(
        folder: DocumentFolder,
        folderName: String,
        files: MutableList<SourceFile>,
        depth: Int,
        budget: IntArray,
    ) {
        for (child in folder.children().values) {
            if (--budget[0] < 0) return
            if (child.isDirectory) {
                if (depth < MAX_DEPTH) {
                    collect(DocumentFolder(appContext.contentResolver, child.uri), child.name, files, depth + 1, budget)
                }
                continue
            }
            val kind = NativeSaves.importKind(child.name) ?: continue
            val isState = kind == ImportKind.STATE
            files.add(SourceFile(child.name, child.lastModified, folderName, isState) { folder.read(child) })
        }
    }

    // endregion

    /** Copies one file, converting it on the way (see class description). */
    private fun copy(
        file: SourceFile,
        targetName: String,
        target: Target,
        system: String?,
        counters: Counters,
        statesTarget: () -> Target?,
    ) {
        // Within one import the newest of two sources with the same name wins.
        val importedTime = target.imported[targetName]
        if (importedTime != null && importedTime >= file.lastModified) {
            counters.skipped++
            return
        }

        runCatching {
            val bytes = file.read() ?: return
            val converted =
                when {
                    file.name.endsWith(".metadata") -> bytes

                    // Stored like NeoBandit's own states: RetroArch's rzip format.
                    file.isState -> RetroArchStates.decode(bytes)?.let { RetroArchStates.encodeRzip(it) }

                    // Pizza Boy appends extra data after GBA saves (the save itself is the first
                    // 128 KB, the most a GBA game uses); keep just the save.
                    system == GBA && bytes.size > GBA_MAX_SAVE_SIZE -> bytes.copyOf(GBA_MAX_SAVE_SIZE)

                    else -> bytes
                }
            if (converted == null) {
                counters.skipped++
                return
            }
            // NeoBandit: imported saves replace NeoBandit's whatever their dates; the replaced file
            // is kept next to it as "<name>.backup1" (".backup2"... when there are older backups).
            // NeoBandit: the replaced file is copied (not moved) to its backup before the write, and
            // the other files are moved aside only once the new one is written: a failed write
            // leaves everything as it was.
            if (importedTime == null) {
                if (!file.isState) backupFallbackSave(targetName)
                target.folder.keepCopy(targetName)
            }
            target.folder.write(targetName, converted)
            if (importedTime == null) {
                // A state's info file (disk, state version) belongs to the state it replaces; keep it
                // with that one, unless this import brought its own.
                val metadataName = "$targetName.metadata"
                if (file.isState && !file.name.endsWith(".metadata") && metadataName !in target.imported) {
                    target.folder.backup(metadataName)
                }
                if (!file.isState) backupAutoSaveState(targetName, statesTarget())
            }
            target.imported[targetName] = file.lastModified
            if (file.isState) counters.states++ else counters.saves++
        }.onFailure { Timber.w(it, "Could not import ${file.name}") }
    }

    /**
     * With "Autosave on exit" a game opens from its autosave state, which holds the old in-game save
     * too: it's kept as a backup so the game starts from the imported save. An autosave state
     * imported in the same go is left alone.
     */
    private fun backupAutoSaveState(
        saveName: String,
        statesTarget: Target?,
    ) {
        if (statesTarget == null) return
        val autoSaveName = saveName.removeSuffix(".srm") + ".state.auto"
        if (autoSaveName in statesTarget.imported) return
        runCatching {
            statesTarget.folder.backup(autoSaveName)
            statesTarget.folder.backup("$autoSaveName.metadata")
        }.onFailure { Timber.w(it, "Could not keep $autoSaveName as a backup") }
    }

    /**
     * A copy of the save left in app storage (when writing to the folder failed) would otherwise be
     * moved over the imported one: it's kept as a backup there too.
     */
    private fun backupFallbackSave(saveName: String) {
        val current = File(directoriesManager.getSavesDirectory(), saveName)
        if (!current.exists()) return
        val backup =
            generateSequence(1) { it + 1 }
                .map { File(current.parentFile, "$saveName${ExternalSavesStorage.BACKUP_SUFFIX}$it") }
                .first { !it.exists() }
        // NeoBandit: never deleted: it may be the newest progress. If it can't be kept, this save
        // isn't imported (the error skips it).
        if (!current.renameTo(backup)) {
            current.copyTo(backup)
            current.delete()
        }
    }

    companion object {
        private const val MAX_DEPTH = 2
        private const val MAX_ENTRIES = 5000
        private const val GBA = "gba"
        private const val GBA_MAX_SAVE_SIZE = 128 * 1024
    }
}
