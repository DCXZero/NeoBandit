package com.swordfish.lemuroid.lib.storage

import android.content.ContentResolver
import android.net.Uri
import android.os.Environment
import android.os.StatFs
import android.provider.DocumentsContract
import java.io.File
import java.io.FileOutputStream

/**
 * A folder the user granted access to through Android's folder picker (Storage Access Framework).
 * [uri] is a document uri built from the picked tree, so it can point to any subfolder of it.
 */
class DocumentFolder(
    private val contentResolver: ContentResolver,
    val uri: Uri,
) {
    data class Child(
        val name: String,
        val uri: Uri,
        val isDirectory: Boolean,
        val lastModified: Long,
        val size: Long,
    )

    private val documentId: String get() = DocumentsContract.getDocumentId(uri)

    fun children(): Map<String, Child> {
        val childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(uri, documentId)
        val projection =
            arrayOf(
                DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                DocumentsContract.Document.COLUMN_MIME_TYPE,
                DocumentsContract.Document.COLUMN_LAST_MODIFIED,
                DocumentsContract.Document.COLUMN_SIZE,
            )
        val result = mutableMapOf<String, Child>()
        contentResolver.query(childrenUri, projection, null, null, null)?.use { cursor ->
            while (cursor.moveToNext()) {
                val name = cursor.getString(1) ?: continue
                result[name] =
                    Child(
                        name = name,
                        uri = DocumentsContract.buildDocumentUriUsingTree(uri, cursor.getString(0)),
                        isDirectory = cursor.getString(2) == DocumentsContract.Document.MIME_TYPE_DIR,
                        lastModified = cursor.getLong(3),
                        size = cursor.getLong(4),
                    )
            }
        }
        return result
    }

    fun isEmpty(): Boolean = children().isEmpty()

    /**
     * Returns the subfolder [name], creating it if needed (and allowed). Lookups and creation are
     * serialized and remembered, so parallel callers (e.g. many covers downloading at once) never
     * create the same folder twice (Android would name the copies "name (1)").
     */
    fun subFolder(
        name: String,
        create: Boolean = true,
    ): DocumentFolder? {
        val key = "$uri/$name"
        knownFolders[key]?.let { return DocumentFolder(contentResolver, it) }

        synchronized(folderLock) {
            knownFolders[key]?.let { return DocumentFolder(contentResolver, it) }
            // NeoBandit: phone storage ignores case, so "roms" and "ROMS" are the same folder: an
            // existing folder in other capitals is used rather than creating "ROMS (1)".
            val children = children()
            val existing =
                children[name]
                    ?: children.values.firstOrNull { it.isDirectory && it.name.equals(name, ignoreCase = true) }
            val folderUri =
                when {
                    existing != null && existing.isDirectory -> {
                        existing.uri
                    }

                    existing != null -> {
                        return null
                    }

                    !create -> {
                        return null
                    }

                    else -> {
                        DocumentsContract.createDocument(
                            contentResolver,
                            uri,
                            DocumentsContract.Document.MIME_TYPE_DIR,
                            name,
                        ) ?: return null
                    }
                }
            knownFolders[key] = folderUri
            return DocumentFolder(contentResolver, folderUri)
        }
    }

    fun delete(child: Child): Boolean {
        knownFolders.keys.removeAll { it.startsWith(child.uri.toString()) || it.endsWith("/${child.name}") }
        return runCatching { DocumentsContract.deleteDocument(contentResolver, child.uri) }.getOrDefault(false)
    }

    /** Follows [path] (e.g. "states", "mgba"), creating missing folders if [create] is true. */
    fun subFolder(
        path: List<String>,
        create: Boolean = true,
    ): DocumentFolder? {
        var current: DocumentFolder? = this
        for (name in path) current = current?.subFolder(name, create)
        return current
    }

    fun read(child: Child): ByteArray? = contentResolver.openInputStream(child.uri)?.use { it.readBytes() }

    fun read(name: String): ByteArray? = children()[name]?.let { read(it) }

    fun write(
        name: String,
        data: ByteArray,
        existing: Child? = children()[name],
    ): Uri {
        val fileUri =
            existing?.uri
                ?: DocumentsContract.createDocument(contentResolver, uri, MIME_TYPE_BINARY, name)
                ?: throw IllegalStateException("Could not create $name")
        // NeoBandit: through a file descriptor where the storage gives one, so the data can be
        // flushed to the disk before the file counts as written (a power loss can't then lose it).
        val descriptor = runCatching { contentResolver.openFileDescriptor(fileUri, "wt") }.getOrNull()
        if (descriptor != null) {
            descriptor.use {
                val output = FileOutputStream(it.fileDescriptor)
                output.write(data)
                output.flush()
                runCatching { it.fileDescriptor.sync() }
            }
        } else {
            contentResolver.openOutputStream(fileUri, "wt")?.use { it.write(data) }
                ?: throw IllegalStateException("Could not open $name")
        }
        return fileUri
    }

    /**
     * NeoBandit: free bytes on the storage holding this folder, when it's on the device's own
     * storage or an SD card; null when it can't be known (e.g. a cloud folder).
     */
    fun freeBytes(): Long? =
        runCatching {
            FileFolders.file(uri)?.let { return StatFs(it.path).availableBytes }
            if (uri.authority != EXTERNAL_STORAGE_AUTHORITY) return null
            val volume = documentId.substringBefore(':')
            val root =
                if (volume.equals("primary", ignoreCase = true)) {
                    Environment.getExternalStorageDirectory()
                } else {
                    File("/storage/$volume")
                }
            StatFs(root.path).availableBytes
        }.getOrNull()

    /**
     * Writes [name] so that an interrupted write never leaves a half-written file in its place: the
     * data goes to "[name].tmp" first, which then replaces the old file. If the app is killed
     * between the two steps, "[name].tmp" holds the complete new data (see [TEMP_SUFFIX] readers).
     * Writes of the same file never overlap (an autosave and the exit save can come together), and
     * each one looks at the folder afresh once it has its turn.
     */
    fun writeSafely(
        name: String,
        data: ByteArray,
    ) = synchronized(writeLocks.computeIfAbsent("$uri/$name") { Any() }) {
        writeSafelyLocked(name, data, children())
    }

    private fun writeSafelyLocked(
        name: String,
        data: ByteArray,
        children: Map<String, Child>,
    ) {
        val tempName = name + TEMP_SUFFIX
        children[tempName]?.let { deleteFile(it.uri) }
        // NeoBandit: with too little room the write isn't tried: the old file stays as it is.
        freeBytes()?.let { free ->
            if (free < data.size + LowStorage.SAVE_MARGIN_BYTES) throw NoStorageException("No room to write $name")
        }
        val existing = children[name]
        if (existing == null) {
            val fileUri = write(name, data, null)
            // A file that doesn't read back as written is removed: the caller keeps the data
            // elsewhere (app storage).
            if (!isWritten(fileUri, data)) {
                deleteFile(fileUri)
                throw java.io.IOException("$name was not written completely")
            }
            return
        }
        val tempUri = write(tempName, data, null)
        // NeoBandit: the old file is only removed once the new one reads back exactly as written (a
        // full storage or a provider error can leave it short or damaged without an error).
        if (!isWritten(tempUri, data)) {
            deleteFile(tempUri)
            throw java.io.IOException("$name was not written completely")
        }
        if (!deleteFile(existing.uri)) {
            // The old file stays (a rename would get another name, e.g. "Game (1).srm", never read):
            // write over it, then drop the temporary copy.
            write(name, data, existing)
            deleteFile(tempUri)
            return
        }
        val renamed = runCatching { DocumentsContract.renameDocument(contentResolver, tempUri, name) }.getOrNull()
        if (renamed == null) {
            // This storage can't rename files: write the file itself, then drop the temporary copy.
            write(name, data, null)
            deleteFile(tempUri)
        }
    }

    /** Whether the file at [fileUri] reads back byte for byte as [expected]. */
    private fun isWritten(
        fileUri: Uri,
        expected: ByteArray,
    ): Boolean =
        runCatching {
            contentResolver.openInputStream(fileUri)?.use { input ->
                val buffer = ByteArray(BUFFER_SIZE)
                var offset = 0
                while (true) {
                    val count = input.read(buffer)
                    if (count < 0) break
                    if (offset + count > expected.size) return@use false
                    for (i in 0 until count) {
                        if (buffer[i] != expected[offset + i]) return@use false
                    }
                    offset += count
                }
                offset == expected.size
            }
        }.getOrNull() == true

    /** Renames [child] to [newName] in place; copies it under that name when the storage can't rename. */
    fun rename(
        child: Child,
        newName: String,
    ): Boolean {
        val renamed = runCatching { DocumentsContract.renameDocument(contentResolver, child.uri, newName) }.getOrNull()
        if (renamed != null) return true
        val data = read(child) ?: return false
        return runCatching { write(newName, data, null) }.isSuccess
    }

    fun deleteFile(fileUri: Uri): Boolean =
        runCatching {
            DocumentsContract.deleteDocument(contentResolver, fileUri)
        }.getOrDefault(false)

    companion object {
        /**
         * The folder [uri] stands for: a subfolder's address as it is, or the picked folder's own. (Android's
         * isDocumentUri only knows providers that file managers list, which FileFolders' isn't.)
         */
        fun documentUri(uri: Uri): Uri =
            if (DOCUMENT in listOf(uri.pathSegments.getOrNull(0), uri.pathSegments.getOrNull(2))) {
                uri
            } else {
                DocumentsContract.buildDocumentUriUsingTree(uri, DocumentsContract.getTreeDocumentId(uri))
            }

        private const val DOCUMENT = "document"

        const val MIME_TYPE_BINARY = "application/octet-stream"
        const val TEMP_SUFFIX = ".tmp"
        private const val EXTERNAL_STORAGE_AUTHORITY = "com.android.externalstorage.documents"
        private const val BUFFER_SIZE = 64 * 1024

        private val folderLock = Any()
        private val writeLocks = java.util.concurrent.ConcurrentHashMap<String, Any>()
        private val knownFolders = java.util.concurrent.ConcurrentHashMap<String, Uri>()

        /** Forget remembered folders, e.g. after the NeoBandit folder is chosen again. */
        fun clearKnownFolders() = knownFolders.clear()
    }
}
