package com.swordfish.lemuroid.lib.saves

import android.content.Context
import android.net.Uri
import android.provider.DocumentsContract
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.lemuroid.lib.storage.MainFolder
import timber.log.Timber
import java.io.File

/**
 * Lemuroid-S: the folder a core writes its own save files in (high scores, NVRAM, memory cards...).
 *
 * FBNeo and MAME 2003-Plus read and write them straight in the Lemuroid-S folder, through
 * LibretroDroid's folder access (a "saf://" path, opened with the libretro VFS): there is no copy
 * anywhere else. FBNeo adds "fbneo/" itself (saves/fbneo/), MAME 2003-Plus gets saves/mame/ (with
 * its own subfolder option off it makes hi/, nvram/, cfg/... there).
 *
 * The other cores get the app's saves folder. So do these two if the folder can't be reached this
 * way (a storage provider that doesn't name its files by path): their files then stay in app
 * storage, shown in the file manager's "Core saves" folder like the other cores' files.
 */
class CoreSaveFolders(
    private val appContext: Context,
    private val directoriesManager: DirectoriesManager,
) {
    fun savesDirectoryFor(coreID: CoreID): String {
        val subPath = IN_MAIN_FOLDER[coreID] ?: return directoriesManager.getSavesDirectory().absolutePath
        return inMainFolder(subPath)
            ?: File(directoriesManager.getSavesDirectory(), subPath.joinToString("/")).apply { mkdirs() }.absolutePath
    }

    private fun inMainFolder(subPath: List<String>): String? =
        runCatching {
            val main = MainFolder(appContext)
            val treeUri = main.getTreeUri() ?: return null
            val folder = main.folder(MainFolder.SAVES, *subPath.toTypedArray()) ?: return null
            // FBNeo keeps file paths in 260-byte buffers: a longer one would be cut and the files lost.
            safPath(treeUri, folder.uri)?.takeIf { it.toByteArray().size <= MAX_PATH_BYTES }
        }.onFailure { Timber.w(it, "Core saves folder unavailable") }.getOrNull()

    /**
     * The "saf://" path LibretroDroid opens [folder] with: the tree, then the folder's path inside it.
     * Null unless the provider finds the folder again from that path (document ids made of paths,
     * like the device storage and memory cards have).
     */
    private fun safPath(
        treeUri: String,
        folder: Uri,
    ): String? {
        val tree = Uri.parse(treeUri)
        val treeDocumentId = DocumentsContract.getTreeDocumentId(tree)
        val documentId = DocumentsContract.getDocumentId(folder)
        if (!documentId.startsWith(treeDocumentId) || documentId.length == treeDocumentId.length) return null
        val relative = documentId.substring(treeDocumentId.length).let { if (it.startsWith("/")) it else "/$it" }

        // The same document LibretroDroid's folder access will ask for.
        val probe = DocumentsContract.buildDocumentUriUsingTree(tree, treeDocumentId + relative)
        val isFolder =
            appContext.contentResolver
                .query(probe, arrayOf(DocumentsContract.Document.COLUMN_MIME_TYPE), null, null, null)
                ?.use { it.moveToFirst() && it.getString(0) == DocumentsContract.Document.MIME_TYPE_DIR } == true
        if (!isFolder) return null

        return SAF_SCHEME + encodeTree(treeUri) + relative
    }

    companion object {
        private const val SAF_SCHEME = "saf://"

        /** Room left for "/fbneo/<romset>.memcard" and the like within FBNeo's 260 bytes. */
        private const val MAX_PATH_BYTES = 200

        /** Cores whose own save files live in the Lemuroid-S folder, and where inside saves/. */
        private val IN_MAIN_FOLDER =
            mapOf(
                CoreID.FBNEO to emptyList(),
                CoreID.MAME2003PLUS to listOf("mame"),
            )

        /** As LibretroDroid's retro_vfs_path_join_saf: "%" and "/" escaped, so the tree stays one segment. */
        internal fun encodeTree(treeUri: String): String = treeUri.replace("%", "%25").replace("/", "%2F")
    }
}
