package com.swordfish.lemuroid.drive

import android.app.Activity
import android.content.Context
import com.google.api.client.http.ByteArrayContent
import com.google.api.client.util.DateTime
import com.google.api.services.drive.Drive
import com.swordfish.lemuroid.common.kotlin.SharedPreferencesDelegates
import com.swordfish.lemuroid.common.kotlin.writeBytesAtomic
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.lemuroid.lib.saves.CoreSavesBackup
import com.swordfish.lemuroid.lib.saves.ExternalSavesStorage
import com.swordfish.lemuroid.lib.savesync.SaveSyncManager
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.lemuroid.lib.storage.DocumentFolder
import com.swordfish.lemuroid.lib.storage.MainFolder
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.job
import kotlinx.coroutines.withContext
import timber.log.Timber
import java.io.ByteArrayOutputStream
import java.io.File
import java.security.MessageDigest
import java.text.SimpleDateFormat

/** Save sync with the app's private Google Drive folder. [signIn]: links the account, or unlinks it. */
open class DriveSaveSyncManager(
    private val appContext: Context,
    private val directoriesManager: DirectoriesManager,
    private val access: DriveAccess,
    private val signIn: Class<out Activity>,
) : SaveSyncManager() {
    private val externalSavesStorage = ExternalSavesStorage(appContext)

    /**
     * NeoBandit: for each synced file, the content (md5) both sides had after the last sync, and the
     * local date then. Comparing with it tells which side changed since, instead of trusting dates
     * (files in the NeoBandit folder can't keep the date of a downloaded save).
     */
    private val syncState = SharedPreferencesHelper.getSaveSyncStatePreferences(appContext)

    private var lastSyncTimestamp: Long by SharedPreferencesDelegates.LongDelegate(
        SharedPreferencesHelper.getSharedPreferences(appContext),
        appContext.getString(com.swordfish.lemuroid.lib.R.string.pref_key_last_save_sync),
        0L,
    )

    override fun getProvider(): String = "Google Drive"

    override fun getSettingsActivity(): Class<out Activity>? = signIn

    override fun isSupported(): Boolean = true

    override fun isConfigured(): Boolean = access.accountEmail() != null

    override fun getLastSyncInfo(): String {
        val dateString =
            if (lastSyncTimestamp > 0) {
                SimpleDateFormat.getDateTimeInstance().format(lastSyncTimestamp)
            } else {
                "-"
            }
        return appContext.getString(R.string.gdrive_last_sync_completed, dateString)
    }

    override fun getConfigInfo(): String {
        val email = access.accountEmail()
        return if (!email.isNullOrEmpty()) {
            appContext.getString(R.string.gdrive_connected_summary, email)
        } else if (email != null) {
            // NeoBandit: linked, but the account's email isn't known (yet).
            appContext.getString(R.string.gdrive_connected_summary, getProvider())
        } else {
            appContext.getString(R.string.gdrive_connected_none_summary)
        }
    }

    override suspend fun sync(
        cores: Set<CoreID>,
        onProgress: (done: Int, all: Int) -> Unit,
    ): Unit =
        withContext(Dispatchers.IO) {
            val job = coroutineContext.job
            synchronized(SYNC_LOCK) {
                stopIfAsked = { job.ensureActive() }
                val saveSyncResult =
                    runCatching {
                        performSaveSyncForCores(cores, onProgress)
                    }

                saveSyncResult.onFailure {
                    Timber.e(it, "Error while performing save sync.")
                }
            }
        }

    /**
     * Throws once the sync was cancelled: a game that was waiting for it starts, and nothing may write its saves
     * then. Of the sync that has the lock.
     */
    private var stopIfAsked: () -> Unit = {}

    private fun performSaveSyncForCores(
        cores: Set<CoreID>,
        onProgress: (done: Int, all: Int) -> Unit,
    ) {
        val drive = DriveFactory(access).create() ?: return
        // What each folder has is found out first: how much there is to do is known then.
        val files = mutableListOf<() -> Unit>()
        // One that can't be read doesn't hold back the ones before it.
        val problem = runCatching { listFiles(drive, cores, files) }.exceptionOrNull()

        files.forEachIndexed { index, sync ->
            stopIfAsked()
            onProgress(index, files.size)
            sync()
        }
        problem?.let { throw it }

        lastSyncTimestamp = System.currentTimeMillis()
    }

    /** Adds to [files] what syncs each file. */
    private fun listFiles(
        drive: Drive,
        cores: Set<CoreID>,
        files: MutableList<() -> Unit>,
    ) {
        // Battery saves and states live in the NeoBandit folder (saves/<system>, states/<system>), and
        // so do FBNeo's and MAME 2003-Plus's own save files (saves/fbneo, saves/mame/hi...).
        // NeoBandit: saves/core-saves-backup is left out: it's a copy of the core saves synced below.
        mainFolderTree(MainFolder.SAVES)?.let {
            files +=
                filesToSync(drive, getOrCreateAppDataFolder("saves"), it, null) { path ->
                    !path.startsWith("${CoreSavesBackup.FOLDER}/")
                }
        }

        // Saves that the other cores write themselves (PSP SAVEDATA, 3DS, DOS...) are in app storage.
        // Only save data, as in the NeoBandit folder's backup: not Lemuroid's own fallback saves
        // (*.srm, they move to the NeoBandit folder), installed 3DS titles, PSP system files or files
        // over 50 MB.
        val coreSavesRoot = directoriesManager.getSavesDirectory()
        files +=
            filesToSync(
                drive,
                getOrCreateAppDataFolder("core-saves"),
                LocalTree.Files(coreSavesRoot) {
                    CoreSavesBackup.isCoreSave(it.relativeTo(coreSavesRoot).invariantSeparatorsPath, it.length())
                },
                null,
            ) { path -> CoreSavesBackup.isCoreSave(path, 0) }

        if (cores.isNotEmpty()) {
            mainFolderTree(MainFolder.STATES)?.let {
                files += filesToSync(drive, getOrCreateAppDataFolder("states"), it, systemFolders(cores))
            }
            files +=
                filesToSync(
                    drive,
                    getOrCreateAppDataFolder("state-previews"),
                    LocalTree.Files(directoriesManager.getStatesPreviewDirectory()),
                    cores.map { it.coreName }.toSet(),
                )
        }
    }

    override fun computeSavesSpace(): String {
        val size = mainFolderTree(MainFolder.SAVES)?.files()?.values?.sumOf { it.size } ?: 0L
        return android.text.format.Formatter
            .formatShortFileSize(appContext, size)
    }

    override fun computeStatesSpace(core: CoreID): String {
        val folders = systemFolders(setOf(core))
        val size =
            mainFolderTree(MainFolder.STATES)
                ?.files()
                ?.filterKeys { path -> folders.any { path.startsWith(it) } }
                ?.values
                ?.sumOf { it.size } ?: 0L
        return android.text.format.Formatter
            .formatShortFileSize(appContext, size)
    }

    /** The NeoBandit saves or states folder, if it can be reached. */
    private fun mainFolderTree(name: String): LocalTree? =
        externalSavesStorage.mainFolder.folder(name)?.let { LocalTree.Documents(it) }

    /** Path prefixes ("gba/", ...) of the system folders whose states the [cores] write. */
    private fun systemFolders(cores: Set<CoreID>): Set<String> =
        cores
            .flatMap { GameSystem.findSystemForCore(it) }
            .map { "${MainFolder.systemFolderName(it.id.dbname)}/" }
            .toSet()

    /** Each does one of the folder's files. */
    private fun filesToSync(
        drive: Drive,
        remoteFolderId: String,
        localTree: LocalTree,
        prefixes: Set<String>?,
        include: (String) -> Boolean = { true },
    ): List<() -> Unit> {
        stopIfAsked()
        val remoteFiles = getRemoteFiles(drive, remoteFolderId)
        val remoteFilesMap = buildRemoteFileMap(remoteFiles)
        val localFilesMap = localTree.files()

        // NeoBandit: backups stay on the device (they change at every game session).
        return getFilteredKeys(remoteFilesMap.keys + localFilesMap.keys, prefixes)
            .filter {
                !isLocalBackup(it) && include(it)
            }.map { path ->
                { handleFileSync(drive, remoteFolderId, localTree, path, remoteFilesMap[path], localFilesMap) }
            }
    }

    /** Backups of saves ("Game.srm.bak1", "Game.state.auto.bak2.metadata", "Game.srm.backup1"...). */
    private fun isLocalBackup(path: String): Boolean = LOCAL_BACKUP.containsMatchIn(path)

    private fun getFilteredKeys(
        keys: Set<String>,
        prefixes: Set<String>?,
    ): Set<String> {
        if (prefixes == null) return keys
        return keys.filter { key -> prefixes.any { key.startsWith(it) } }.toSet()
    }

    private fun handleFileSync(
        drive: Drive,
        remoteParentFolderId: String,
        localTree: LocalTree,
        path: String,
        remoteFile: com.google.api.services.drive.model.File?,
        localFiles: Map<String, LocalTree.Entry>,
    ) {
        val localFile = localFiles[path]
        Timber.i("Handling file pair: $path")
        val stateKey = "$remoteParentFolderId/$path"

        runCatching {
            if (remoteFile != null && localFile == null) {
                downloadToLocal(drive, remoteFile, localTree, path)
                recordSynced(stateKey, remoteFile.md5Checksum, UNKNOWN_DATE)
            } else if (remoteFile == null && localFile != null) {
                val data = localFile.read()
                onLocalOnly(remoteParentFolderId, localFile, data, drive)
                recordSynced(stateKey, md5(data), localFile.lastModified)
            } else if (remoteFile != null && localFile != null) {
                syncBoth(drive, localTree, path, stateKey, remoteFile, localFile, localFiles.keys)
            }
        }.onFailure { Timber.w(it, "Could not sync $path") }
    }

    /** A file on both sides: copies the side that changed since the last sync, or the newer one. */
    private fun syncBoth(
        drive: Drive,
        localTree: LocalTree,
        path: String,
        stateKey: String,
        remoteFile: com.google.api.services.drive.model.File,
        localFile: LocalTree.Entry,
        localPaths: Set<String>,
    ) {
        val last = syncedState(stateKey)
        val localMd5 =
            if (last != null && last.second == localFile.lastModified) last.first else md5(localFile.read())
        val remoteMd5 = remoteFile.md5Checksum

        if (localMd5 == remoteMd5) {
            recordSynced(stateKey, localMd5, localFile.lastModified)
            return
        }

        val localChanged = last == null || localMd5 != last.first
        val remoteChanged = last == null || remoteMd5 != last.first
        val upload =
            when {
                localChanged && !remoteChanged -> true

                remoteChanged && !localChanged -> false

                // Changed on both sides, or never synced: the newer one wins.
                else -> remoteFile.modifiedTime.value < localFile.lastModified
            }

        // Changed on both sides: the one that loses can still be brought back, as with imported saves.
        if (localChanged && remoteChanged) {
            val lost = if (upload) download(drive, remoteFile) else localFile.read()
            val copy = generateSequence(1) { it + 1 }.map { "$path.backup$it" }.first { it !in localPaths }
            if (lost != null) localTree.write(copy, lost, System.currentTimeMillis())
        }

        if (upload) {
            onLocalUpdated(localFile, drive, remoteFile)
            recordSynced(stateKey, localMd5, localFile.lastModified)
        } else {
            downloadToLocal(drive, remoteFile, localTree, path)
            recordSynced(stateKey, remoteMd5, UNKNOWN_DATE)
        }
    }

    /** (md5, local date) after the last sync of a file, if it was synced before. */
    private fun syncedState(key: String): Pair<String, Long>? {
        val value = syncState.getString(key, null) ?: return null
        val md5 = value.substringBefore('|')
        val date = value.substringAfter('|').toLongOrNull() ?: UNKNOWN_DATE
        return md5 to date
    }

    private fun recordSynced(
        key: String,
        md5: String?,
        localDate: Long,
    ) {
        if (md5 == null) return
        syncState.edit().putString(key, "$md5|$localDate").apply()
    }

    private fun onLocalUpdated(
        localFile: LocalTree.Entry,
        drive: Drive,
        remoteFile: com.google.api.services.drive.model.File,
    ) {
        Timber.i("Local file updated ${localFile.path}")

        val mediaContent = ByteArrayContent(MIME_TYPE, localFile.read())
        val metadata =
            com.google.api.services.drive.model
                .File()
        metadata.modifiedTime = DateTime(localFile.lastModified)
        drive
            .files()
            .update(remoteFile.id, metadata, mediaContent)
            .execute()
    }

    private fun onLocalOnly(
        remoteParentFolderId: String,
        localFile: LocalTree.Entry,
        data: ByteArray,
        drive: Drive,
    ) {
        Timber.i("Local-only file detected ${localFile.path}")

        val metadata =
            com.google.api.services.drive.model
                .File()
        metadata.parents = listOf(remoteParentFolderId)
        metadata.name = localFile.path
        // NeoBandit: 1.1.4 only knows the property. A path too long for it is only in the name.
        if ((GDRIVE_PROPERTY_LOCAL_PATH + localFile.path).toByteArray().size <= MAX_PROPERTY_BYTES) {
            metadata.appProperties = mapOf(GDRIVE_PROPERTY_LOCAL_PATH to localFile.path)
        }
        metadata.modifiedTime = DateTime(localFile.lastModified)
        val mediaContent = ByteArrayContent(MIME_TYPE, data)
        drive
            .files()
            .create(metadata, mediaContent)
            .setFields("id")
            .execute()
    }

    private fun downloadToLocal(
        drive: Drive,
        remoteFile: com.google.api.services.drive.model.File,
        localTree: LocalTree,
        path: String,
    ) {
        val data = download(drive, remoteFile) ?: return
        stopIfAsked()
        Timber.i("Downloading file to $path")
        localTree.write(path, data, remoteFile.modifiedTime.value)
    }

    /** Null if it's empty: that's no save. */
    private fun download(
        drive: Drive,
        remoteFile: com.google.api.services.drive.model.File,
    ): ByteArray? {
        // Not "size", which is the number of fields that Drive answered with.
        if (remoteFile.getSize() == 0L) return null
        val output = ByteArrayOutputStream()
        drive
            .files()
            .get(remoteFile.id)
            .executeMediaAndDownloadTo(output)
        return output.toByteArray()
    }

    private fun buildRemoteFileMap(
        remoteFiles: Sequence<com.google.api.services.drive.model.File>,
    ): Map<String, com.google.api.services.drive.model.File> =
        remoteFiles
            .groupBy { it.appProperties?.get(GDRIVE_PROPERTY_LOCAL_PATH) ?: it.name }
            // NeoBandit: two devices (or a retried upload) can leave two copies of one save: the
            // newest is used, not whichever Drive listed last.
            .mapValues { (_, files) -> files.maxBy { it.modifiedTime?.value ?: 0L } }

    private fun md5(data: ByteArray): String =
        MessageDigest.getInstance("MD5").digest(data).joinToString("") {
            "%02x".format(it)
        }

    private fun getOrCreateAppDataFolder(folderName: String): String {
        val drive =
            DriveFactory(access).create()
                ?: throw UnsupportedOperationException()

        val query =
            drive
                .files()
                .list()
                .setSpaces("appDataFolder")
                .setQ("name = '$folderName' and mimeType = 'application/vnd.google-apps.folder' and trashed = false")
                // Should there be two, every device uses the same.
                .setOrderBy("createdTime")
                .setFields("files(id)")
                .execute()

        if (query.files.size > 0) {
            return query.files[0].id
        }

        val metadata =
            com.google.api.services.drive.model
                .File()
        metadata.parents = listOf("appDataFolder")
        metadata.name = folderName
        metadata.mimeType = "application/vnd.google-apps.folder"

        val file =
            drive
                .files()
                .create(metadata)
                .setFields("id")
                .execute()

        return file.id
    }

    private fun getRemoteFiles(
        drive: Drive,
        folderId: String,
    ): Sequence<com.google.api.services.drive.model.File> {
        var pageToken: String? = null
        return sequence {
            do {
                val query =
                    "'$folderId' in parents and trashed = false and mimeType = 'application/x-binary'"

                val fields =
                    "nextPageToken, " +
                        "files(id, name, size, appProperties, modifiedTime, parents, md5Checksum)"

                val result =
                    drive
                        .files()
                        .list()
                        .setPageSize(500)
                        .setSpaces("appDataFolder")
                        .setQ(query)
                        .setFields(fields)
                        .setPageToken(pageToken)
                        .execute()

                yieldAll(result.files)
                pageToken = result.nextPageToken
            } while (pageToken != null)
        }
    }

    /** Files on the phone to sync, by path relative to the synced folder ("gba/Game.srm"). */
    private sealed interface LocalTree {
        class Entry(
            val path: String,
            val lastModified: Long,
            val size: Long,
            val read: () -> ByteArray,
        )

        fun files(): Map<String, Entry>

        /** Writes [path] (creating folders), dated [lastModified] where the storage allows it. */
        fun write(
            path: String,
            data: ByteArray,
            lastModified: Long,
        )

        class Files(
            private val root: File,
            private val include: (File) -> Boolean = { true },
        ) : LocalTree {
            override fun files(): Map<String, Entry> =
                root
                    .walkBottomUp()
                    .filter { it.isFile && it.length() > 0 && include(it) }
                    .associate { file ->
                        val path = file.toRelativeString(root)
                        path to Entry(path, file.lastModified(), file.length()) { file.readBytes() }
                    }

            override fun write(
                path: String,
                data: ByteArray,
                lastModified: Long,
            ) {
                val file = File(root, path)
                file.parentFile?.mkdirs()
                file.writeBytesAtomic(data)
                file.setLastModified(lastModified)
            }
        }

        /**
         * The NeoBandit saves/states folder: files at the top and one folder per system, with one
         * more level for MAME 2003-Plus (saves/mame/hi, saves/mame/nvram...).
         */
        class Documents(
            private val root: DocumentFolder,
        ) : LocalTree {
            override fun files(): Map<String, Entry> {
                val result = mutableMapOf<String, Entry>()
                collect(root, "", 0, result)
                return result
            }

            private fun collect(
                folder: DocumentFolder,
                prefix: String,
                depth: Int,
                result: MutableMap<String, Entry>,
            ) {
                val children = folder.children()
                for (child in children.values) {
                    // NeoBandit: a write interrupted before its last step leaves only "<name>.tmp",
                    // which holds the newest data: it stands for "<name>".
                    val name =
                        child.name
                            .takeIf { it.endsWith(DocumentFolder.TEMP_SUFFIX) }
                            ?.removeSuffix(DocumentFolder.TEMP_SUFFIX)
                            ?.takeIf { it !in children }
                            ?: child.name
                    if (child.isDirectory) {
                        if (depth >= MAX_DEPTH) continue
                        val subFolder = folder.subFolder(child.name, create = false) ?: continue
                        collect(subFolder, "$prefix${child.name}/", depth + 1, result)
                    } else if (child.size > 0 && !name.endsWith(DocumentFolder.TEMP_SUFFIX)) {
                        val path = prefix + name
                        result[path] =
                            // A file that can't be read is skipped this time (never sent as empty).
                            Entry(path, child.lastModified, child.size) {
                                folder.read(child) ?: throw java.io.IOException("Could not read $path")
                            }
                    }
                }
            }

            override fun write(
                path: String,
                data: ByteArray,
                lastModified: Long,
            ) {
                val parts = path.split('/')
                val folder = root.subFolder(parts.dropLast(1)) ?: throw IllegalStateException("No folder for $path")
                folder.writeSafely(parts.last(), data)
            }

            companion object {
                private const val MAX_DEPTH = 2
            }
        }
    }

    companion object {
        private const val MIME_TYPE = "application/x-binary"
        private const val UNKNOWN_DATE = -1L
        const val GDRIVE_PROPERTY_LOCAL_PATH = "localPath"

        /** Google's limit for a property's name and value together. */
        private const val MAX_PROPERTY_BYTES = 124
        private val SYNC_LOCK = Object()
        private val LOCAL_BACKUP = Regex("""\.(bak|backup)\d+(\.metadata)?$""")
    }
}
