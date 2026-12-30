package com.swordfish.lemuroid.lib.storage

import android.content.Context
import android.net.Uri
import android.os.ParcelFileDescriptor
import android.provider.DocumentsContract
import java.io.File

/** NeoBandit: files in the same folder as another. */
object SiblingFiles {
    /** Opens the file [name] next to the one at [uri], for reading; null when it isn't there. */
    fun open(
        context: Context,
        uri: Uri,
        name: String,
    ): ParcelFileDescriptor? =
        runCatching {
            if (uri.scheme == "file") {
                val file = File(File(uri.path!!).parentFile, name)
                return ParcelFileDescriptor.open(file, ParcelFileDescriptor.MODE_READ_ONLY)
            }
            // "primary:NeoBandit/ROMS/FBNeo/mslug3.zip". Those of storage that isn't in folders say nothing of the kind.
            val id = DocumentsContract.getDocumentId(uri)
            val folder = id.take(id.indexOfLast { it == '/' || it == ':' } + 1)
            if (folder.isEmpty()) return null
            val sibling = DocumentsContract.buildDocumentUriUsingTree(uri, folder + name)
            context.contentResolver.openFileDescriptor(sibling, "r")
        }.getOrNull()
}
