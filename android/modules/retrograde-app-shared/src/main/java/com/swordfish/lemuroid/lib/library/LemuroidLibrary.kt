/*
 * GameLibrary.kt
 *
 * Copyright (C) 2017 Retrograde Project
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

package com.swordfish.lemuroid.lib.library

import android.content.Context
import com.swordfish.lemuroid.common.coroutines.batchWithSizeAndTime
import com.swordfish.lemuroid.lib.bios.BiosManager
import com.swordfish.lemuroid.lib.library.covers.CustomCoverManager
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import com.swordfish.lemuroid.lib.library.db.entity.DataFile
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.library.db.entity.KeptGameData
import com.swordfish.lemuroid.lib.library.metadata.GameMetadata
import com.swordfish.lemuroid.lib.library.metadata.GameMetadataProvider
import com.swordfish.lemuroid.lib.storage.BaseStorageFile
import com.swordfish.lemuroid.lib.storage.DocumentFolder
import com.swordfish.lemuroid.lib.storage.GroupedStorageFiles
import com.swordfish.lemuroid.lib.storage.MainFolder
import com.swordfish.lemuroid.lib.storage.RomFiles
import com.swordfish.lemuroid.lib.storage.StorageFile
import com.swordfish.lemuroid.lib.storage.StorageProvider
import com.swordfish.lemuroid.lib.storage.StorageProviderRegistry
import com.swordfish.lemuroid.lib.storage.local.DocumentFileParser
import dagger.Lazy
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.FlowPreview
import kotlinx.coroutines.channels.Channel
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.asFlow
import kotlinx.coroutines.flow.buffer
import kotlinx.coroutines.flow.catch
import kotlinx.coroutines.flow.collect
import kotlinx.coroutines.flow.firstOrNull
import kotlinx.coroutines.flow.flatMapConcat
import kotlinx.coroutines.flow.flatMapMerge
import kotlinx.coroutines.flow.flow
import kotlinx.coroutines.flow.mapNotNull
import kotlinx.coroutines.flow.onCompletion
import kotlinx.coroutines.flow.onEach
import timber.log.Timber

class LemuroidLibrary(
    private val appContext: Context,
    private val retrogradedb: RetrogradeDatabase,
    private val storageProviderRegistry: Lazy<StorageProviderRegistry>,
    private val gameMetadataProvider: Lazy<GameMetadataProvider>,
    private val biosManager: BiosManager,
    private val customCoverManager: CustomCoverManager,
) {
    private val preferences by lazy { appContext.getSharedPreferences(LIBRARY_PREFS, Context.MODE_PRIVATE) }

    /** How far a scan is. */
    private class ScanCount(
        /** Providers whose files aren't all listed yet. */
        private var unlisted: Int,
        private val onProgress: (found: Int, done: Int, all: Int) -> Unit,
    ) {
        private var found = 0
        private var done = 0
        private var listed = 0

        @Synchronized
        fun onListed(files: Int) {
            listed += files
        }

        @Synchronized
        fun onAllListed() {
            unlisted--
        }

        @Synchronized
        fun onDone(
            files: Int,
            game: Boolean,
        ) {
            done += files
            if (game) found++
            onProgress(found, done, if (unlisted == 0) listed else 0)
        }
    }

    /** [onProgress]: the games found, and how many of the files are looked at; `all`: 0 until it's known. */
    suspend fun indexLibrary(onProgress: (found: Int, done: Int, all: Int) -> Unit = { _, _, _ -> }) {
        val startedAtMs = System.currentTimeMillis()

        // NeoBandit: games not seen by this scan are removed only when the scan went through. A
        // failed or cancelled scan (e.g. the ROMs folder can't be read) used to remove them all,
        // with their favorites and play time; now the library stays and the error reaches the caller.
        // NeoBandit: BIOS copies are removed only when the BIOS folder could be read in full: a
        // folder or file that failed to read would otherwise look like BIOS the user deleted.
        val biosFolderRead: Boolean
        try {
            runCatching { retrogradedb.dataFileDao().deleteDuplicates() }
            biosFolderRead = indexBiosFolder(startedAtMs)
            indexProviders(startedAtMs, onProgress)
        } catch (e: Throwable) {
            Timber.e(e, "Library indexing stopped due to exception")
            throw e
        }
        cleanUp(startedAtMs, removeBios = biosFolderRead)
        // Only now: a scan that stopped before the end checks them again next time.
        preferences.edit().putInt(DATABASE_VERSION_KEY, gameMetadataProvider.get().databaseVersion).apply()

        val executionTime = System.currentTimeMillis() - startedAtMs
        Timber.i("Library indexing completed in: $executionTime ms")
    }

    /**
     * BIOS files in NeoBandit/bios (like RetroArch's system folder) are checked first; the ROMs
     * folder is still searched afterwards, as Lemuroid does. Subfolders are included.
     *
     * Returns whether the BIOS folder and all its files could be read.
     */
    private fun indexBiosFolder(startedAtMs: Long): Boolean {
        // No folder (not set up, or it couldn't be opened): its BIOS are kept, to be safe.
        val biosFolder = runCatching { MainFolder(appContext).folder(MainFolder.BIOS) }.getOrNull() ?: return false
        return indexBiosFiles(biosFolder, startedAtMs, depth = 0)
    }

    private fun indexBiosFiles(
        folder: DocumentFolder,
        startedAtMs: Long,
        depth: Int,
    ): Boolean {
        val children =
            runCatching { folder.children() }
                .onFailure { Timber.w(it, "Could not list a BIOS folder") }
                .getOrElse { return false }
        var complete = true
        for (child in children.values) {
            if (child.isDirectory) {
                if (depth < MAX_BIOS_DEPTH) {
                    val subFolder = DocumentFolder(appContext.contentResolver, child.uri)
                    complete = indexBiosFiles(subFolder, startedAtMs, depth + 1) && complete
                }
                continue
            }
            runCatching {
                val baseFile = BaseStorageFile(child.name, child.size, child.uri, child.uri.path)
                val storageFile = DocumentFileParser.parseDocumentFile(appContext, baseFile)
                DocumentFileParser.openParsedFile(appContext, baseFile, storageFile)?.use {
                    biosManager.tryAddBiosAfter(storageFile, it, startedAtMs)
                }
            }.onFailure {
                Timber.w(it, "Could not check BIOS file ${child.name}")
                complete = false
            }
        }
        return complete
    }

    @OptIn(FlowPreview::class)
    private suspend fun indexProviders(
        startedAtMs: Long,
        onProgress: (found: Int, done: Int, all: Int) -> Unit,
    ) {
        val gameMetadata = gameMetadataProvider.get()
        val enabledProviders = storageProviderRegistry.get().enabledProviders
        val checkAgain = preferences.getInt(DATABASE_VERSION_KEY, 0) != gameMetadata.databaseVersion
        // NeoBandit: a folder that couldn't be read is reported after the files that were found are
        // added (otherwise the last batch would be dropped), and still stops the removal of games.
        val listingErrors = mutableListOf<Throwable>()
        val count = ScanCount(enabledProviders.count(), onProgress)
        enabledProviders
            .asFlow()
            .flatMapConcat { indexSingleProvider(it, startedAtMs, gameMetadata, listingErrors, checkAgain, count) }
            .collect()
        listingErrors.firstOrNull()?.let { throw it }
    }

    @OptIn(FlowPreview::class)
    private fun indexSingleProvider(
        provider: StorageProvider,
        startedAtMs: Long,
        gameMetadata: GameMetadataProvider,
        listingErrors: MutableList<Throwable>,
        checkAgain: Boolean,
        count: ScanCount,
    ): Flow<Unit> =
        provider
            .listBaseStorageFiles()
            .onEach { count.onListed(it.size) }
            .onCompletion { if (it == null) count.onAllListed() }
            .catch {
                if (it is CancellationException) throw it
                listingErrors.add(it)
            }
            // The list doesn't wait for the files to be read: how many there are is known sooner. After the
            // catch: an error here would drop the files that wait.
            .buffer(Channel.UNLIMITED)
            .flatMapConcat { StorageFilesMerger.mergeDataFiles(provider, it).asFlow() }
            .batchWithSizeAndTime(MAX_BUFFER_SIZE, MAX_TIME)
            .flatMapMerge { processBatch(it, provider, startedAtMs, gameMetadata, checkAgain, count) }

    private suspend fun processBatch(
        batch: List<GroupedStorageFiles>,
        provider: StorageProvider,
        startedAtMs: Long,
        gameMetadata: GameMetadataProvider,
        checkAgain: Boolean,
        count: ScanCount,
    ) = flow<Unit> {
        val entries = batch.map { fetchEntriesFromDatabase(it) }

        val existingEntries =
            entries
                .filterIsInstance<ScanEntry.GameFile>()
                .map {
                    count.onDone(it.file.allFiles().size, game = true)
                    if (checkAgain) {
                        identifyAgain(it, provider, gameMetadata, startedAtMs)
                    } else {
                        reassignArcadeGame(it, gameMetadata)
                    }
                }
        handleExistingEntries(existingEntries, startedAtMs)

        val newEntries =
            entries
                .filterIsInstance<ScanEntry.File>()
                .map { entry ->
                    buildEntryFromMetadata(entry.file, provider, gameMetadata, startedAtMs).also {
                        count.onDone(entry.file.allFiles().size, game = it is ScanEntry.GameFile)
                    }
                }

        handleNewEntries(newEntries, startedAtMs, provider)
    }

    /**
     * NeoBandit: on every scan, arcade games currently using MAME 2003-Plus are checked again, so
     * they move to FBNeo (the preferred arcade core) when FBNeo supports them. Matching only uses
     * the file name and folder, so the files themselves aren't read.
     */
    private suspend fun reassignArcadeGame(
        entry: ScanEntry.GameFile,
        gameMetadata: GameMetadataProvider,
    ): ScanEntry.GameFile {
        val game = entry.game
        if (game.systemId != SystemID.MAME2003PLUS.dbname) return entry

        val file = entry.file.primaryFile
        val storageFile = StorageFile(name = file.name, size = file.size, uri = file.uri, path = file.path)
        val metadata = runCatching { gameMetadata.retrieveMetadata(storageFile) }.getOrNull() ?: return entry
        if (metadata.system != SystemID.FBNEO.dbname) return entry

        Timber.i("Moving ${game.fileName} from MAME 2003-Plus to FBNeo")
        return update(
            entry,
            game.copy(
                systemId = metadata.system,
                title = metadata.name ?: game.title,
                developer = metadata.developer ?: game.developer,
                coverFrontUrl = metadata.thumbnail,
                score = metadata.score,
            ),
        )
    }

    /**
     * NeoBandit: reads a game of the library again, as a new game database may know it better. Its
     * favorite, play time, own name and cover stay; one that can't be read or identified is left as it is.
     */
    private suspend fun identifyAgain(
        entry: ScanEntry.GameFile,
        provider: StorageProvider,
        gameMetadata: GameMetadataProvider,
        startedAtMs: Long,
    ): ScanEntry.GameFile {
        val game = entry.game
        val found = buildEntryFromMetadata(entry.file, provider, gameMetadata, startedAtMs) as? ScanEntry.GameFile
        val identified = found?.game ?: return entry
        val updated =
            game.copy(
                systemId = identified.systemId,
                title = identified.title,
                developer = identified.developer,
                coverFrontUrl = identified.coverFrontUrl,
                score = identified.score,
            )
        return if (updated == game) entry else update(entry, updated)
    }

    private fun update(
        entry: ScanEntry.GameFile,
        game: Game,
    ): ScanEntry.GameFile {
        retrogradedb.gameDao().updateSystemMetadata(
            game.id,
            game.systemId,
            game.title,
            game.developer,
            game.coverFrontUrl,
            game.score,
        )
        return entry.copy(game = game)
    }

    private fun fetchEntriesFromDatabase(storageFile: GroupedStorageFiles): ScanEntry {
        Timber.d("Retrieving scan entry for uri: ${storageFile.primaryFile}")
        val game = retrogradedb.gameDao().selectByFileUri(storageFile.primaryFile.uri.toString())
        // NeoBandit: a BIOS listed as a game before it was recognised (e.g. neogeo.zip) is handled as a
        // new file: imported as a BIOS, and its game entry removed at the end of the scan.
        if (game != null &&
            storageFile.dataFiles.isEmpty() &&
            BiosManager.isKnownBiosName(storageFile.primaryFile.name, storageFile.primaryFile.size)
        ) {
            return ScanEntry.File(storageFile)
        }
        return buildScanEntry(storageFile, game)
    }

    private fun buildScanEntry(
        storageFile: GroupedStorageFiles,
        game: Game?,
    ): ScanEntry {
        // NeoBandit: games of hidden systems are dropped from the library on the next scan.
        return if (game != null && !GameSystem.isHidden(game.systemId)) {
            ScanEntry.GameFile(storageFile, game)
        } else {
            ScanEntry.File(storageFile)
        }
    }

    private fun handleExistingEntries(
        entries: List<ScanEntry.GameFile>,
        startedAtMs: Long,
    ) {
        // One transaction: an update per data file, each committed alone, slowed big scans.
        retrogradedb.runInTransaction {
            updateGames(entries, startedAtMs)
            updateDataFiles(entries, startedAtMs)
        }
    }

    private fun updateGames(
        entries: List<ScanEntry.GameFile>,
        startedAtMs: Long,
    ) {
        // NeoBandit: only lastIndexedAt is written; writing whole rows read at the start of the batch
        // undid favorites, names and play time saved while the scan ran.
        entries
            .map { it.game.id }
            .chunked(SQL_VARIABLES_CHUNK)
            .forEach { retrogradedb.gameDao().updateLastIndexedAt(it, startedAtMs) }
    }

    private fun updateDataFiles(
        entries: List<ScanEntry.GameFile>,
        startedAtMs: Long,
    ) {
        // NeoBandit: known data files are updated in place; inserting them again on every scan left
        // copies behind whenever a scan stopped before its clean-up.
        val dao = retrogradedb.dataFileDao()
        val newDataFiles =
            entries.flatMap { (storageFile, game) ->
                storageFile.dataFiles
                    .map { convertIntoDataFile(game.id, it, startedAtMs) }
                    .filter { dao.touch(it.gameId, it.fileUri, it.fileName, it.path, startedAtMs) == 0 }
            }
        dao.insert(newDataFiles)
    }

    private fun convertIntoDataFile(
        gameId: Int,
        baseStorageFile: BaseStorageFile,
        startedAtMs: Long,
    ): DataFile =
        DataFile(
            gameId = gameId,
            fileUri = baseStorageFile.uri.toString(),
            fileName = baseStorageFile.name,
            lastIndexedAt = startedAtMs,
            path = baseStorageFile.path,
        )

    private fun handleNewEntries(
        entries: List<ScanEntry>,
        startedAtMs: Long,
        provider: StorageProvider,
    ) {
        val gameFiles =
            entries
                .filterIsInstance<ScanEntry.GameFile>()

        val unknownFiles =
            entries
                .filterIsInstance<ScanEntry.File>()
                .flatMap { it.file.allFiles() }

        handleNewGames(gameFiles, startedAtMs)
        handleUnknownFiles(provider, unknownFiles, startedAtMs)
    }

    private fun handleNewGames(
        pairs: List<ScanEntry.GameFile>,
        startedAtMs: Long,
    ) {
        val games =
            pairs
                .map { it.game }

        games.forEach { Timber.d("Insert: $it") }

        val gameIds = retrogradedb.gameDao().insert(games)
        val dataFiles =
            pairs
                .map { it.file.dataFiles }
                .zip(gameIds)
                .flatMap { (files, gameId) ->
                    files.map {
                        convertIntoDataFile(gameId.toInt(), it, startedAtMs)
                    }
                }

        retrogradedb.dataFileDao().insert(dataFiles)
    }

    private fun handleUnknownFiles(
        provider: StorageProvider,
        files: List<BaseStorageFile>,
        startedAtMs: Long,
    ) {
        // NeoBandit: streams are closed, and one unreadable file no longer stops the scan.
        files.forEach { baseStorageFile ->
            runCatching {
                val storageFile = safeStorageFile(provider, baseStorageFile) ?: return@runCatching
                DocumentFileParser.openParsedFile(appContext, baseStorageFile, storageFile)?.use { inputStream ->
                    biosManager.tryAddBiosAfter(storageFile, inputStream, startedAtMs)
                }
            }.onFailure { Timber.w(it, "Could not check ${baseStorageFile.name}") }
        }
    }

    private suspend fun buildEntryFromMetadata(
        groupedStorageFile: GroupedStorageFiles,
        provider: StorageProvider,
        metadataProvider: GameMetadataProvider,
        startedAtMs: Long,
    ): ScanEntry {
        val game =
            sortedFilesForScanning(groupedStorageFile)
                .asFlow()
                .mapNotNull { safeStorageFile(provider, it) }
                .mapNotNull { storageFile ->
                    // NeoBandit: a known BIOS (by CRC) dropped among the games stays a BIOS: matched
                    // by its folder or extension first, it became a bogus game and was never imported.
                    if (groupedStorageFile.dataFiles.isEmpty() && biosManager.isKnownBios(storageFile)) {
                        return@mapNotNull null
                    }
                    val metadata = metadataProvider.retrieveMetadata(storageFile)
                    convertGameMetadataToGame(groupedStorageFile, storageFile, metadata, startedAtMs)
                }.firstOrNull()

        return buildScanEntry(groupedStorageFile, game)
    }

    private fun safeStorageFile(
        provider: StorageProvider,
        baseStorageFile: BaseStorageFile,
    ): StorageFile? =
        runCatching { provider.getStorageFile(baseStorageFile) }
            .getOrNull()

    private fun cleanUp(
        startedAtMs: Long,
        removeBios: Boolean,
    ) {
        if (removeBios) {
            kotlin.runCatching {
                removeDeletedBios(startedAtMs)
            }
        }
        kotlin.runCatching {
            removeDeletedGames(startedAtMs)
        }
        kotlin.runCatching {
            restoreKeptData()
        }
        kotlin.runCatching {
            removeDeletedDataFiles(startedAtMs)
        }
    }

    private fun removeDeletedBios(startedAtMs: Long) {
        biosManager.deleteBiosBefore(startedAtMs)
    }

    private fun sortedFilesForScanning(groupedStorageFile: GroupedStorageFiles): List<BaseStorageFile> =
        groupedStorageFile.dataFiles.sortedBy {
            it.name
        } + listOf(groupedStorageFile.primaryFile)

    private fun convertGameMetadataToGame(
        groupedStorageFile: GroupedStorageFiles,
        storageFile: StorageFile,
        gameMetadata: GameMetadata?,
        lastIndexedAt: Long,
    ): Game? {
        if (gameMetadata == null || GameSystem.isHidden(gameMetadata.system!!)) {
            return null
        }

        val gameSystem = GameSystem.findById(gameMetadata.system!!)

        // If the databased matched a data file (as with bin/cue) we force link the primary filename
        val fileName =
            if (groupedStorageFile.dataFiles.isNotEmpty()) {
                groupedStorageFile.primaryFile.name
            } else {
                storageFile.name
            }

        return Game(
            fileName = fileName,
            fileUri = groupedStorageFile.primaryFile.uri.toString(),
            title = gameMetadata.name ?: groupedStorageFile.primaryFile.name,
            systemId = gameSystem.id.dbname,
            developer = gameMetadata.developer,
            coverFrontUrl = gameMetadata.thumbnail,
            lastIndexedAt = lastIndexedAt,
            score = gameMetadata.score,
        )
    }

    private fun removeDeletedDataFiles(startedAtMs: Long) {
        Timber.d("Deleting data files from db before: $startedAtMs")
        val dataFiles = retrogradedb.dataFileDao().selectByLastIndexedAtLessThan(startedAtMs)
        retrogradedb.dataFileDao().delete(dataFiles)
    }

    private fun removeDeletedGames(startedAtMs: Long) {
        Timber.d("Deleting games from db before: $startedAtMs")
        val games = retrogradedb.gameDao().selectByLastIndexedAtLessThan(startedAtMs)

        // NeoBandit: the user's data (custom cover file included) is kept for when the game is
        // found again, e.g. in a new ROMs folder; only Factory reset clears it.
        retrogradedb.runInTransaction {
            retrogradedb.keptGameDataDao().insert(games.mapNotNull { KeptGameData.of(it) })
            retrogradedb.gameDao().delete(games)
        }
    }

    /**
     * NeoBandit: games found again (same system and file name, e.g. in a new ROMs folder) get back
     * the favorite, play time, last played, custom name and cover kept when they left the library.
     * Runs after [removeDeletedGames], since a folder change inserts the new games first.
     */
    private fun restoreKeptData() {
        val gameDao = retrogradedb.gameDao()
        val keptDao = retrogradedb.keptGameDataDao()
        keptDao.selectFound().forEach { found ->
            val game = gameDao.selectByIdBlocking(found.gameId) ?: return@forEach
            val kept = found.data
            val coverUri =
                game.customCoverUri
                    ?: kept.customCoverUri?.let { customCoverManager.moveCover(it, game.id) }
            gameDao.restoreUserData(
                id = game.id,
                isFavorite = game.isFavorite || kept.isFavorite,
                lastPlayedAt = listOfNotNull(game.lastPlayedAt, kept.lastPlayedAt).maxOrNull(),
                playTimeMillis = game.playTimeMillis + kept.playTimeMillis,
                customName = game.customName ?: kept.customName,
                customCoverUri = coverUri,
            )
            keptDao.delete(kept.systemId, kept.fileName)
        }
    }

    fun getGameFiles(
        game: Game,
        dataFiles: List<DataFile>,
    ): RomFiles {
        val provider = storageProviderRegistry.get()
        return provider.getProvider(game).getGameRomFiles(game, dataFiles)
    }

    private sealed class ScanEntry {
        data class GameFile(
            val file: GroupedStorageFiles,
            val game: Game,
        ) : ScanEntry()

        data class File(
            val file: GroupedStorageFiles,
        ) : ScanEntry()
    }

    companion object {
        private const val LIBRARY_PREFS = "neobandit_library"

        /** The game database the whole library was last checked with. */
        private const val DATABASE_VERSION_KEY = "database_version"

        // We batch database updates to avoid unnecessary UI updates.
        const val MAX_BUFFER_SIZE = 200
        private const val SQL_VARIABLES_CHUNK = 500
        const val MAX_TIME = 5000

        private const val MAX_BIOS_DEPTH = 2
    }
}
