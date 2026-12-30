package com.swordfish.lemuroid.lib.storage.local

import android.content.Context
import android.net.Uri
import android.provider.DocumentsContract
import androidx.documentfile.provider.DocumentFile
import com.swordfish.lemuroid.common.kotlin.isZipped
import com.swordfish.lemuroid.lib.R
import com.swordfish.lemuroid.lib.library.db.entity.DataFile
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.lemuroid.lib.storage.BaseStorageFile
import com.swordfish.lemuroid.lib.storage.RomFiles
import com.swordfish.lemuroid.lib.storage.StorageFile
import com.swordfish.lemuroid.lib.storage.StorageProvider
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.emptyFlow
import kotlinx.coroutines.flow.flow
import timber.log.Timber
import java.io.InputStream

class StorageAccessFrameworkProvider(
    private val context: Context,
) : StorageProvider {
    override val id: String = "access_framework"

    override val name: String = context.getString(R.string.local_storage)

    override val uriSchemes = listOf("content")

    override val enabledByDefault = true

    override fun listBaseStorageFiles(): Flow<List<BaseStorageFile>> =
        getExternalFolder()?.let { folder ->
            traverseDirectoryEntries(Uri.parse(folder))
        } ?: emptyFlow()

    override fun getStorageFile(baseStorageFile: BaseStorageFile): StorageFile? =
        DocumentFileParser.parseDocumentFile(context, baseStorageFile)

    private fun getExternalFolder(): String? {
        val prefString = context.getString(R.string.pref_key_extenral_folder)
        val preferenceManager = SharedPreferencesHelper.getLegacySharedPreferences(context)
        return preferenceManager.getString(prefString, null)
    }

    private fun traverseDirectoryEntries(rootUri: Uri): Flow<List<BaseStorageFile>> =
        flow {
            val directoryDocumentIds = mutableListOf<String>()
            // The ROMs folder can be a picked folder or a subfolder inside one (e.g. NeoBandit/ROMS).
            val rootDocumentId =
                if (DocumentsContract.isDocumentUri(context, rootUri)) {
                    DocumentsContract.getDocumentId(rootUri)
                } else {
                    DocumentsContract.getTreeDocumentId(rootUri)
                }
            rootDocumentId?.let { directoryDocumentIds.add(it) }
            var failedFolders = 0
            var firstError: Throwable? = null

            while (directoryDocumentIds.isNotEmpty()) {
                val currentDirectoryDocumentId = directoryDocumentIds.removeAt(0)

                val result =
                    runCatching {
                        listBaseStorageFiles(rootUri, currentDirectoryDocumentId)
                    }
                if (result.isFailure) {
                    Timber.e(result.exceptionOrNull(), "Error while listing files")
                    // NeoBandit: the ROMs folder itself can't be read (e.g. access was removed): stop,
                    // so the library isn't emptied as if the folder had no games.
                    if (currentDirectoryDocumentId == rootDocumentId) throw result.exceptionOrNull()!!
                    failedFolders++
                    firstError = firstError ?: result.exceptionOrNull()
                }

                val (files, directories) =
                    result.getOrDefault(
                        listOf<BaseStorageFile>() to listOf<String>(),
                    )

                emit(files)
                directoryDocumentIds.addAll(directories)
            }

            // Games in folders that couldn't be read must not be removed from the library.
            if (failedFolders > 0) {
                throw java.io.IOException("Could not read $failedFolders folder(s) of the ROMs folder", firstError)
            }
        }

    private fun listBaseStorageFiles(
        treeUri: Uri,
        rootDocumentId: String,
    ): Pair<List<BaseStorageFile>, List<String>> {
        val resultFiles = mutableListOf<BaseStorageFile>()
        val resultDirectories = mutableListOf<String>()

        val childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, rootDocumentId)

        Timber.d("Querying files in directory: $childrenUri")

        val projection =
            arrayOf(
                DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                DocumentsContract.Document.COLUMN_SIZE,
                DocumentsContract.Document.COLUMN_MIME_TYPE,
            )
        // NeoBandit: a missing cursor means the folder can't be read (storage removed, folder gone),
        // not that it's empty: failing here keeps the library from being emptied.
        val cursor =
            context.contentResolver.query(childrenUri, projection, null, null, null)
                ?: throw java.io.IOException("Could not list $childrenUri")
        cursor.use {
            while (it.moveToNext()) {
                val documentId = it.getString(0)
                val documentName = it.getString(1) ?: continue
                val documentSize = it.getLong(2)
                val mimeType = it.getString(3)

                if (mimeType == DocumentsContract.Document.MIME_TYPE_DIR) {
                    // NeoBandit: hidden folders and NeoBandit's own covers/saves/states folders
                    // (when the ROMs folder is the NeoBandit folder itself) hold no games: thousands
                    // of cover images would only slow the scan down.
                    val isSkipped = documentName.startsWith(".") || documentName.lowercase() in SKIPPED_FOLDERS
                    if (!isSkipped) resultDirectories.add(documentId)
                } else {
                    val documentUri =
                        DocumentsContract.buildDocumentUriUsingTree(
                            treeUri,
                            documentId,
                        )
                    resultFiles.add(
                        BaseStorageFile(
                            name = documentName,
                            size = documentSize,
                            uri = documentUri,
                            path = documentUri.path,
                        ),
                    )
                }
            }
        }

        return resultFiles to resultDirectories
    }

    /**
     * Opens the game's files in place through the folder access Android granted. Nothing is copied:
     * a ROM inside a zip is passed as the zip plus the ROM's name, and LibretroDroid unzips it in memory.
     */
    override fun getGameRomFiles(
        game: Game,
        dataFiles: List<DataFile>,
    ): RomFiles {
        val originalDocumentUri = Uri.parse(game.fileUri)
        val originalDocument = DocumentFile.fromSingleUri(context, originalDocumentUri)!!

        // Some providers don't report zips as application/zip: check the name too.
        val looksZipped = originalDocument.isZipped() || originalDocument.name?.endsWith(".zip", true) == true
        val isZipped = looksZipped && originalDocument.name != game.fileName
        if (isZipped && dataFiles.isEmpty()) {
            val zipEntry =
                RomFiles.Virtual.Entry(
                    "${RomFiles.VIRTUAL_FILE_PATH}/${originalDocument.name ?: "game.zip"}",
                    context.contentResolver.openFileDescriptor(originalDocumentUri, "r")!!,
                )
            return RomFiles.Virtual(listOf(zipEntry), archiveEntry = game.fileName)
        }
        return getGameRomFilesVirtual(game, dataFiles)
    }

    private fun getGameRomFilesVirtual(
        game: Game,
        dataFiles: List<DataFile>,
    ): RomFiles {
        val gameEntry = getGameRomVirtual(game)
        val dataEntries = dataFiles.map { getDataFileVirtual(it) }
        return RomFiles.Virtual(listOf(gameEntry) + dataEntries + RomFiles.otherArcadeZips(context, game))
    }

    private fun getDataFileVirtual(dataFile: DataFile): RomFiles.Virtual.Entry =
        RomFiles.Virtual.Entry(
            "${RomFiles.VIRTUAL_FILE_PATH}/${dataFile.fileName}",
            context.contentResolver.openFileDescriptor(Uri.parse(dataFile.fileUri), "r")!!,
        )

    private fun getGameRomVirtual(game: Game): RomFiles.Virtual.Entry =
        RomFiles.Virtual.Entry(
            "${RomFiles.VIRTUAL_FILE_PATH}/${game.fileName}",
            context.contentResolver.openFileDescriptor(Uri.parse(game.fileUri), "r")!!,
        )

    private companion object {
        val SKIPPED_FOLDERS = setOf("covers", "saves", "states", "cheats")
    }

    override fun getInputStream(uri: Uri): InputStream? = context.contentResolver.openInputStream(uri)
}
