package com.swordfish.lemuroid.app.shared.storage

import android.database.Cursor
import android.database.MatrixCursor
import android.os.CancellationSignal
import android.os.ParcelFileDescriptor
import android.provider.DocumentsContract.Document
import android.provider.DocumentsContract.Root
import android.provider.DocumentsProvider
import android.webkit.MimeTypeMap
import com.swordfish.lemuroid.lib.storage.DocumentFolder
import com.swordfish.lemuroid.lib.storage.FileFolders
import java.io.File
import java.io.FileNotFoundException

/** NeoBandit: the folders of [FileFolders], for the app itself. It isn't in the system's file manager. */
class FileFoldersProvider : DocumentsProvider() {
    override fun onCreate() = true

    override fun queryRoots(projection: Array<out String>?): Cursor =
        MatrixCursor(projection ?: arrayOf(Root.COLUMN_ROOT_ID))

    override fun queryDocument(
        documentId: String,
        projection: Array<out String>?,
    ): Cursor = MatrixCursor(projection ?: COLUMNS).apply { addFile(existing(documentId)) }

    override fun queryChildDocuments(
        parentDocumentId: String,
        projection: Array<out String>?,
        sortOrder: String?,
    ): Cursor {
        // Not an empty folder, but one that can't be read: a drive taken out, or no permission.
        val files = fileOf(parentDocumentId).listFiles() ?: throw FileNotFoundException(parentDocumentId)
        return MatrixCursor(projection ?: COLUMNS, files.size).apply { files.forEach { addFile(it) } }
    }

    override fun isChildDocument(
        parentDocumentId: String,
        documentId: String,
    ): Boolean = fileOf(documentId).startsWith(fileOf(parentDocumentId))

    override fun openDocument(
        documentId: String,
        mode: String,
        signal: CancellationSignal?,
    ): ParcelFileDescriptor = ParcelFileDescriptor.open(existing(documentId), ParcelFileDescriptor.parseMode(mode))

    override fun createDocument(
        parentDocumentId: String,
        mimeType: String,
        displayName: String,
    ): String {
        val file = named(fileOf(parentDocumentId), displayName)
        val created = runCatching { if (mimeType == Document.MIME_TYPE_DIR) file.mkdir() else file.createNewFile() }
        if (created.getOrNull() != true) throw FileNotFoundException("Could not create $file")
        return file.path
    }

    override fun renameDocument(
        documentId: String,
        displayName: String,
    ): String {
        val file = existing(documentId)
        val renamed = named(file.parentFile ?: throw FileNotFoundException(documentId), displayName)
        if (renamed.exists() || !file.renameTo(renamed)) throw FileNotFoundException("Could not rename $file")
        return renamed.path
    }

    override fun deleteDocument(documentId: String) {
        if (!existing(documentId).deleteRecursively()) throw FileNotFoundException("Could not delete $documentId")
    }

    private fun fileOf(documentId: String): File {
        val file = File(documentId)
        if (!file.isAbsolute || file.path.split('/').any { it == ".." }) throw FileNotFoundException(documentId)
        return file
    }

    private fun existing(documentId: String): File =
        fileOf(documentId).takeIf { it.exists() } ?: throw FileNotFoundException(documentId)

    private fun named(
        folder: File,
        name: String,
    ): File {
        if ('/' in name || name == "." || name == "..") throw FileNotFoundException(name)
        return File(folder, name)
    }

    private fun MatrixCursor.addFile(file: File) {
        val isFolder = file.isDirectory
        val row = newRow()
        for (column in columnNames) {
            val value: Any? =
                when (column) {
                    Document.COLUMN_DOCUMENT_ID -> file.path
                    Document.COLUMN_DISPLAY_NAME -> file.name
                    Document.COLUMN_MIME_TYPE -> if (isFolder) Document.MIME_TYPE_DIR else typeOf(file)
                    Document.COLUMN_SIZE -> if (isFolder) null else file.length()
                    Document.COLUMN_LAST_MODIFIED -> file.lastModified()
                    Document.COLUMN_FLAGS -> if (isFolder) FOLDER_FLAGS else FILE_FLAGS
                    else -> null
                }
            row.add(value)
        }
    }

    private fun typeOf(file: File): String =
        MimeTypeMap.getSingleton().getMimeTypeFromExtension(file.extension.lowercase())
            ?: DocumentFolder.MIME_TYPE_BINARY

    private companion object {
        const val EDIT_FLAGS = Document.FLAG_SUPPORTS_DELETE or Document.FLAG_SUPPORTS_RENAME
        const val FOLDER_FLAGS = Document.FLAG_DIR_SUPPORTS_CREATE or EDIT_FLAGS
        const val FILE_FLAGS = Document.FLAG_SUPPORTS_WRITE or EDIT_FLAGS

        val COLUMNS =
            arrayOf(
                Document.COLUMN_DOCUMENT_ID,
                Document.COLUMN_DISPLAY_NAME,
                Document.COLUMN_MIME_TYPE,
                Document.COLUMN_FLAGS,
                Document.COLUMN_SIZE,
                Document.COLUMN_LAST_MODIFIED,
            )
    }
}
