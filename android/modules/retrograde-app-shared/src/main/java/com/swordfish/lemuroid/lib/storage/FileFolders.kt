package com.swordfish.lemuroid.lib.storage

import android.content.Context
import android.net.Uri
import android.provider.DocumentsContract
import java.io.File

/**
 * NeoBandit: folders the app opens with the storage permission, up to Android 10: the NeoBandit folder it makes, and
 * those of its own picker, on TVs without Android's. They get the same kind of address as
 * Android's picker gives, answered by the app itself (FileFoldersProvider), so the rest of the app sees no difference.
 * A document's ID is its path.
 */
object FileFolders {
    private const val AUTHORITY_SUFFIX = ".folders"

    fun treeUri(
        context: Context,
        folder: File,
    ): Uri = DocumentsContract.buildTreeDocumentUri(context.packageName + AUTHORITY_SUFFIX, folder.absolutePath)

    /** The file or folder at [uri], or null for those of Android's picker. */
    fun file(uri: Uri): File? {
        if (uri.authority?.endsWith(AUTHORITY_SUFFIX) != true) return null
        // tree/<ID>, or tree/<ID>/document/<ID>.
        return uri.pathSegments.let { it.getOrNull(3) ?: it.getOrNull(1) }?.let { File(it) }
    }

    /** Whether the app may still open the folder picked at [tree]. */
    fun isAllowed(
        context: Context,
        tree: Uri,
        write: Boolean = false,
    ): Boolean {
        val file = file(tree)
        if (file != null) return if (write) file.canWrite() else file.canRead()
        return context.contentResolver.persistedUriPermissions.any {
            it.uri == tree && it.isReadPermission && (!write || it.isWritePermission)
        }
    }
}
