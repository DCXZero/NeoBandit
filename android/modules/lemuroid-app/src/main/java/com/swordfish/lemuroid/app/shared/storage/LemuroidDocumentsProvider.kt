package com.swordfish.lemuroid.app.shared.storage

import android.content.Context
import android.database.ContentObserver
import android.database.Cursor
import android.database.CursorWrapper
import android.database.MatrixCursor
import android.database.MergeCursor
import android.net.Uri
import android.os.Binder
import android.os.CancellationSignal
import android.os.Handler
import android.os.Looper
import android.os.ParcelFileDescriptor
import android.provider.DocumentsContract
import android.provider.DocumentsContract.Document
import android.provider.DocumentsContract.Root
import android.provider.DocumentsProvider
import android.webkit.MimeTypeMap
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.lib.saves.CoreSavesBackup
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.lemuroid.lib.storage.DocumentFolder
import com.swordfish.lemuroid.lib.storage.MainFolder
import java.io.File
import java.io.FileNotFoundException

/**
 * NeoBandit: a "NeoBandit Saves" entry in the sidebar of Android's file manager and file picker
 * (DocumentsUI and file managers built on it), like Dolphin's or RetroArch's. Not offered when picking a
 * whole folder (no FLAG_SUPPORTS_IS_CHILD), so it can't be chosen as the ROMs or NeoBandit folder itself.
 *
 * Only saves and states: the NeoBandit folder's saves and states folders, wherever it was picked
 * (internal storage, SD card, USB), and "Core saves": the save files that cores other than FBNeo and
 * MAME 2003-Plus write themselves in app storage (PSP, 3DS, DOS...), only the save data among them.
 * Nothing is copied: every request is passed on with the access NeoBandit already has, or opens the
 * real file. The NeoBandit folder's backup of the core saves (saves/core-saves-backup,
 * [CoreSavesBackup]) is left out.
 *
 * ROMs, BIOS, covers, cheats, cores, other app storage and other files are not shown (also not by their
 * id: only ids inside saves, states and core saves are served). Protected by MANAGE_DOCUMENTS, which only the system
 * holds: other apps reach it only through files the user picks.
 */
class LemuroidDocumentsProvider : DocumentsProvider() {
    override fun onCreate(): Boolean = true

    private val appContext get() = requireNotNull(context)
    private val resolver get() = appContext.contentResolver
    private val authority get() = "${appContext.packageName}.documents"

    /** Any listing shown: one uri, so a change anywhere refreshes the open folder. */
    private val changesUri get() = DocumentsContract.buildRootsUri(authority)

    override fun queryRoots(projection: Array<out String>?): Cursor {
        val result = MatrixCursor(projection ?: ROOT_PROJECTION)
        // NeoBandit: no entry until the NeoBandit folder is chosen (it would be empty). Choosing it
        // refreshes the sidebar (MainFolder.setFromPickedTree).
        result.setNotificationUri(resolver, changesUri)
        if (!MainFolder(appContext).isSet()) return result
        result.newRow().apply {
            add(Root.COLUMN_ROOT_ID, ROOT_ID)
            add(Root.COLUMN_DOCUMENT_ID, ROOT_DOCUMENT)
            add(Root.COLUMN_TITLE, appContext.getString(R.string.documents_root_title))
            add(Root.COLUMN_ICON, R.mipmap.lemuroid_launcher)
            add(Root.COLUMN_FLAGS, Root.FLAG_SUPPORTS_CREATE)
        }
        return result
    }

    override fun queryDocument(
        documentId: String,
        projection: Array<out String>?,
    ): Cursor {
        val columns = projection ?: DOCUMENT_PROJECTION
        val result = MatrixCursor(columns)
        result.setNotificationUri(resolver, changesUri)
        when {
            documentId == ROOT_DOCUMENT -> {
                addRoot(result)
            }

            documentId.startsWith(CORE) -> {
                addCoreRow(result, documentId, coreFile(documentId))
            }

            isMainFolderChild(documentId) -> {
                // The NeoBandit folder's saves or states: not deletable or renamable.
                tree {
                    copyRows(
                        resolver.query(treeUri(documentId), withNeeded(columns), null, null, null),
                        result,
                        KEPT_FLAGS,
                    )
                }
                if (result.count == 0) throw FileNotFoundException(documentId)
            }

            else -> {
                val document =
                    tree { treeCursor(resolver.query(treeUri(documentId), columns, null, null, null), columns) }
                // Gone (or its storage provider died): "not found", as the contract expects.
                if (document == null || document.count == 0) {
                    document?.close()
                    throw FileNotFoundException(documentId)
                }
                return MergeCursor(arrayOf(document, result))
            }
        }
        return result
    }

    override fun queryChildDocuments(
        parentDocumentId: String,
        projection: Array<out String>?,
        sortOrder: String?,
    ): Cursor {
        val columns = projection ?: DOCUMENT_PROJECTION
        val result = MatrixCursor(columns)
        // Our own changes refresh every listing; the NeoBandit folder's provider adds its own (e.g. a
        // copy into the folder finishing), as its cursor stays open inside the merged one.
        result.setNotificationUri(resolver, changesUri)
        val folder: Cursor? =
            when {
                // The NeoBandit folder's saves and states folders, created if missing (so saves can be
                // copied in before the first game). Found through the app's own folder lookup, whatever ids
                // the storage uses.
                parentDocumentId == ROOT_DOCUMENT -> {
                    val main = mainFolder()
                    if (main != null) {
                        MAIN_SHOWN.forEach { name ->
                            runCatching {
                                val uri = asApp { MainFolder(appContext).folder(name)?.uri } ?: return@runCatching
                                tree {
                                    copyRows(
                                        resolver.query(uri, withNeeded(columns), null, null, null),
                                        result,
                                        KEPT_FLAGS,
                                    )
                                }
                            }
                        }
                        // App storage can be unavailable (shared storage being checked): no row then.
                        runCatching { addCoreRow(result, CORE, coreRoot()) }
                        // Rows are copied, so the NeoBandit folder's own listing stays open (showing nothing)
                        // just to pass on its changes: saves or states created or removed outside this entry.
                        val notifier =
                            runCatching { tree { queryChildren(main, arrayOf(Document.COLUMN_DOCUMENT_ID)) } }
                        notifier.getOrNull()?.let { return MergeCursor(arrayOf(result, NotifyOnlyCursor(it))) }
                    }
                    null
                }

                parentDocumentId.startsWith(CORE) -> {
                    addCoreChildren(result, parentDocumentId)
                    null
                }

                // The saves folder, without the core saves backup (a copy, not to be edited).
                isMainFolderChild(parentDocumentId) -> {
                    tree {
                        val source = queryChildren(treeUri(parentDocumentId), withNeeded(columns))
                        copyRows(source, result, PASSED_FLAGS, close = false) { name ->
                            !name.equals(CoreSavesBackup.FOLDER, ignoreCase = true)
                        }
                        source?.let { NotifyOnlyCursor(it) }
                    }
                }

                else -> {
                    tree { treeCursor(queryChildren(treeUri(parentDocumentId), columns), columns) }
                }
            }
        // Ours first: a merged cursor reports the first one's columns, and the folder's listing kept
        // open for its notifications also has the id and flags columns, which may not have been asked for.
        return if (folder == null) result else MergeCursor(arrayOf(result, folder))
    }

    override fun openDocument(
        documentId: String,
        mode: String,
        signal: CancellationSignal?,
    ): ParcelFileDescriptor {
        if (documentId.startsWith(CORE)) {
            val file = coreFile(documentId)
            if (!file.isFile) throw FileNotFoundException(documentId)
            // A change written through the file manager refreshes the listing (size, date) when closed.
            return ParcelFileDescriptor.open(
                file,
                ParcelFileDescriptor.parseMode(mode),
                Handler(Looper.getMainLooper()),
            ) { notifyChanged() }
        }
        return tree {
            resolver.openFileDescriptor(treeUri(documentId), mode, signal) ?: throw FileNotFoundException(documentId)
        }
    }

    override fun createDocument(
        parentDocumentId: String,
        mimeType: String,
        displayName: String,
    ): String {
        if (parentDocumentId.startsWith(CORE)) return createCoreDocument(parentDocumentId, mimeType, displayName)
        // Nothing new at the top: only inside saves and states.
        val parent = treeUri(parentDocumentId)
        val id =
            tree {
                val created =
                    DocumentsContract.createDocument(resolver, parent, mimeType, displayName)
                        ?: throw FileNotFoundException(displayName)
                treeId(created)
            }
        notifyChanged()
        return id
    }

    override fun deleteDocument(documentId: String) {
        if (documentId.startsWith(CORE)) {
            val file = coreFile(documentId)
            if (!isCoreRemovable(documentId, file)) throw UnsupportedOperationException()
            if (!(if (file.isDirectory) file.deleteRecursively() else file.delete())) {
                throw FileNotFoundException(documentId)
            }
            notifyChanged()
            return
        }
        if (isKept(documentId)) throw UnsupportedOperationException()
        tree {
            if (!DocumentsContract.deleteDocument(resolver, treeUri(documentId))) {
                throw FileNotFoundException(documentId)
            }
        }
        folderChanged()
    }

    override fun renameDocument(
        documentId: String,
        displayName: String,
    ): String? {
        if (documentId.startsWith(CORE)) return renameCoreDocument(documentId, displayName)
        if (isKept(documentId)) throw UnsupportedOperationException()
        val newId =
            tree {
                val uri = treeUri(documentId)
                val oldName = MainFolder.displayName(appContext, uri)
                val renamed = DocumentsContract.renameDocument(resolver, uri, displayName)
                val newName = if (renamed == null) MainFolder.displayName(appContext, uri) else null
                when {
                    renamed != null -> treeId(renamed)

                    // Null is also "renamed, same id" (and a failure on Android 9 and older); the
                    // storage may have adjusted the name (e.g. ':' on SD cards), so any change counts.
                    newName != null && newName != oldName -> documentId

                    else -> throw FileNotFoundException(displayName)
                }
            }
        folderChanged()
        return newId.takeIf { it != documentId }
    }

    private fun notifyChanged() = resolver.notifyChange(changesUri, null, false)

    /** After a delete or rename in the NeoBandit folder: the app's remembered subfolders may be gone. */
    private fun folderChanged() {
        DocumentFolder.clearKnownFolders()
        notifyChanged()
    }

    /**
     * Runs a request to the NeoBandit folder's provider. Lost access or a moved folder shows up there
     * as SecurityException or IllegalArgumentException: passed on as "not found", which apps expect.
     */
    private inline fun <T> tree(block: () -> T): T =
        try {
            asApp(block)
        } catch (e: SecurityException) {
            throw FileNotFoundException(e.message)
        } catch (e: IllegalArgumentException) {
            throw FileNotFoundException(e.message)
        } catch (e: IllegalStateException) {
            throw FileNotFoundException(e.message)
        }

    /**
     * The app's own folders (FileFolders) are answered in this same process, where a request would still count as
     * the file manager's, which has no access to them.
     */
    private inline fun <T> asApp(block: () -> T): T {
        val caller = Binder.clearCallingIdentity()
        return try {
            block()
        } finally {
            Binder.restoreCallingIdentity(caller)
        }
    }

    /** The columns asked for plus id and flags, which the rows we pass on need. */
    private fun withNeeded(columns: Array<out String>): Array<String> =
        (columns.toList() + Document.COLUMN_DOCUMENT_ID + Document.COLUMN_FLAGS).distinct().toTypedArray()

    /** Ids of the NeoBandit folder's saves and states folders (null where missing). */
    private fun mainShownIds(): List<String> =
        MAIN_SHOWN
            .mapNotNull { name ->
                runCatching { asApp { MainFolder(appContext).folder(name, create = false)?.uri } }.getOrNull()
            }.map { DocumentsContract.getDocumentId(it) }

    /** The entry's top folder and the NeoBandit folder's saves/states folders: kept as they are. */
    private fun isKept(documentId: String): Boolean = documentId == ROOT_DOCUMENT || isMainFolderChild(documentId)

    private fun isMainFolderChild(documentId: String): Boolean {
        if (!documentId.startsWith(TREE)) return false
        val id = documentId.removePrefix(TREE).trimEnd('/')
        return mainShownIds().any { it.equals(id, ignoreCase = true) }
    }

    /** The NeoBandit folder's document uri, or null when it isn't set or can't be reached. */
    private fun mainFolder(): Uri? {
        val main = MainFolder(appContext)
        if (asApp { main.checkAccess() } != MainFolder.Access.OK) return null
        return main.getRoot()?.uri
    }

    /** A document of the NeoBandit folder, through the tree NeoBandit has access to. */
    private fun treeUri(documentId: String): Uri {
        if (!documentId.startsWith(TREE)) throw FileNotFoundException(documentId)
        // No access check here (one query less per file): a folder that can't be reached fails anyway.
        val main = MainFolder(appContext).getRoot()?.uri ?: throw FileNotFoundException(documentId)
        val id = documentId.removePrefix(TREE)
        // NeoBandit: "saves/../ROMS", "saves/." or "saves/" would pass the path check below while the
        // storage resolves them to another folder.
        val segments = (if (id.startsWith('/')) id else id.substringAfter(':')).split('/')
        if (id.endsWith("/") || segments.any { it == "." || it == ".." } || segments.drop(1).any { it.isEmpty() }) {
            throw FileNotFoundException(documentId)
        }
        if (!isInsideShown(id, DocumentsContract.getDocumentId(main))) throw FileNotFoundException(documentId)
        return DocumentsContract.buildDocumentUriUsingTree(main, id)
    }

    /**
     * Whether [id] is the NeoBandit folder's saves or states folder or inside them. Checked by path where the
     * storage uses path ids ("primary:NeoBandit/saves/gba", internal storage and SD cards); storage with
     * other ids (some USB providers) can't be checked this way, and the listings only lead to saves/states.
     */
    private fun isInsideShown(
        id: String,
        mainId: String,
    ): Boolean {
        if (!id.startsWith("$mainId/")) {
            return !id.startsWith(mainId) &&
                mainShownIds().none { it.startsWith("$mainId/") }
        }
        val parts = id.removePrefix("$mainId/").split('/')
        if (parts.size >= 2 && parts[0].equals(MainFolder.SAVES, ignoreCase = true) &&
            parts[1].equals(CoreSavesBackup.FOLDER, ignoreCase = true)
        ) {
            return false
        }
        return parts[0].lowercase() in MAIN_SHOWN
    }

    private fun treeId(uri: Uri) = TREE + DocumentsContract.getDocumentId(uri)

    private fun queryChildren(
        documentUri: Uri,
        columns: Array<out String>,
    ): Cursor? =
        resolver.query(
            DocumentsContract.buildChildDocumentsUriUsingTree(
                documentUri,
                DocumentsContract.getDocumentId(documentUri),
            ),
            columns,
            null,
            null,
            null,
        )

    /**
     * Rows of the NeoBandit folder's provider with our ids, flags limited to [flagsMask], only those
     * whose name passes [keep]. [source] is closed unless [close] is false.
     */
    private fun copyRows(
        source: Cursor?,
        result: MatrixCursor,
        flagsMask: Int,
        close: Boolean = true,
        keep: (String) -> Boolean = { true },
    ) {
        if (source == null) return
        val cursor = TreeCursor(source)
        try {
            val columns = result.columnNames
            val indexes = columns.map { cursor.getColumnIndex(it) }
            val flagsIndex = cursor.getColumnIndex(Document.COLUMN_FLAGS)
            val nameIndex = cursor.getColumnIndex(Document.COLUMN_DISPLAY_NAME)
            while (cursor.moveToNext()) {
                if (nameIndex >= 0 && !keep(cursor.getString(nameIndex) ?: "")) continue
                val row = result.newRow()
                indexes.forEach { index ->
                    when {
                        index < 0 -> row.add(null)
                        index == flagsIndex -> row.add(cursor.getInt(index) and flagsMask)
                        cursor.getType(index) == Cursor.FIELD_TYPE_INTEGER -> row.add(cursor.getLong(index))
                        else -> row.add(cursor.getString(index))
                    }
                }
            }
        } finally {
            if (close) cursor.close() else cursor.moveToPosition(-1)
        }
    }

    /**
     * The NeoBandit folder's provider rows with our ids and only the actions we pass on. Kept open (not
     * copied) so its own change notifications still reach the listing. Copied when its columns aren't
     * the ones asked for, as the merged cursor needs the same columns on both sides.
     */
    private fun treeCursor(
        source: Cursor?,
        columns: Array<out String>,
    ): Cursor? {
        if (source == null) return null
        if (source.columnNames.contentEquals(columns)) return TreeCursor(source)
        val copy = MatrixCursor(columns)
        TreeCursor(source).use { cursor ->
            val indexes = columns.map { cursor.getColumnIndex(it) }
            while (cursor.moveToNext()) {
                val row = copy.newRow()
                indexes.forEach { index ->
                    when {
                        index < 0 -> row.add(null)
                        cursor.getType(index) == Cursor.FIELD_TYPE_INTEGER -> row.add(cursor.getLong(index))
                        else -> row.add(cursor.getString(index))
                    }
                }
            }
        }
        return copy
    }

    /** Shows no rows; kept only so the wrapped cursor's change notifications reach the listing. */
    private class NotifyOnlyCursor(
        cursor: Cursor,
    ) : CursorWrapper(cursor) {
        override fun getCount(): Int = 0

        override fun moveToPosition(position: Int): Boolean = false

        override fun moveToFirst(): Boolean = false

        override fun moveToNext(): Boolean = false
    }

    private class TreeCursor(
        cursor: Cursor,
    ) : CursorWrapper(cursor) {
        private val idIndex = cursor.getColumnIndex(Document.COLUMN_DOCUMENT_ID)
        private val flagsIndex = cursor.getColumnIndex(Document.COLUMN_FLAGS)

        override fun getString(columnIndex: Int): String? =
            if (columnIndex == idIndex) TREE + super.getString(columnIndex) else super.getString(columnIndex)

        override fun getInt(columnIndex: Int): Int =
            if (columnIndex == flagsIndex) super.getInt(columnIndex) and PASSED_FLAGS else super.getInt(columnIndex)

        override fun getLong(columnIndex: Int): Long =
            if (columnIndex == flagsIndex) {
                super.getLong(columnIndex) and PASSED_FLAGS.toLong()
            } else {
                super.getLong(columnIndex)
            }
    }

    private fun coreRoot(): File = DirectoriesManager(appContext).getSavesDirectory()

    /** The app-storage file of a "core:" id (that may not exist yet), if it is save data or a folder for it. */
    private fun coreFile(documentId: String): File {
        if (!documentId.startsWith(CORE)) throw FileNotFoundException(documentId)
        val path = documentId.removePrefix(CORE)
        if (path.isEmpty()) return coreRoot()
        val segments = path.split('/')
        if (segments.any { it.isEmpty() || it == "." || it == ".." }) throw FileNotFoundException(documentId)
        val file = File(coreRoot(), path)
        val allowed =
            if (file.isDirectory) {
                CoreSavesBackup.isCoreSaveFolder(path)
            } else {
                CoreSavesBackup.isCoreSave(path, if (file.exists()) file.length() else 0)
            }
        if (!allowed) throw FileNotFoundException(documentId)
        return file
    }

    /** "Core saves" (the top) or one of its files and folders. */
    private fun addCoreRow(
        result: MatrixCursor,
        documentId: String,
        file: File,
    ) {
        if (!file.exists()) throw FileNotFoundException(documentId)
        val isTop = documentId == CORE
        val isFolder = file.isDirectory
        val flags =
            when {
                isTop -> {
                    Document.FLAG_DIR_SUPPORTS_CREATE
                }

                isFolder -> {
                    Document.FLAG_DIR_SUPPORTS_CREATE or
                        (if (isCoreRemovable(documentId, file)) EDIT_FLAGS else 0)
                }

                else -> {
                    Document.FLAG_SUPPORTS_WRITE or EDIT_FLAGS
                }
            }
        result.newRow().apply {
            add(Document.COLUMN_DOCUMENT_ID, documentId)
            add(
                Document.COLUMN_DISPLAY_NAME,
                if (isTop) appContext.getString(R.string.documents_core_saves) else file.name,
            )
            add(Document.COLUMN_MIME_TYPE, if (isFolder) Document.MIME_TYPE_DIR else mimeType(file.name))
            add(Document.COLUMN_FLAGS, flags)
            add(Document.COLUMN_SIZE, if (isFolder) null else file.length())
            add(Document.COLUMN_LAST_MODIFIED, file.lastModified())
        }
    }

    /**
     * The save files and save folders in a "core:" folder. Folders with no saves in them (cores' own
     * cache folders...) are left out, unless they are empty (just made in the file manager).
     */
    private fun addCoreChildren(
        result: MatrixCursor,
        parentId: String,
    ) {
        val folder = coreFile(parentId)
        if (!folder.isDirectory) throw FileNotFoundException(parentId)
        val prefix = parentId.removePrefix(CORE).let { if (it.isEmpty()) "" else "$it/" }
        for (child in folder.listFiles().orEmpty().sortedBy { it.name.lowercase() }) {
            val path = prefix + child.name
            val shown =
                if (child.isDirectory) {
                    CoreSavesBackup.isCoreSaveFolder(path) &&
                        (child.list().isNullOrEmpty() || hasCoreSaves(child, path))
                } else {
                    CoreSavesBackup.isCoreSave(path, child.length())
                }
            if (shown) addCoreRow(result, CORE + path, child)
        }
    }

    private fun hasCoreSaves(
        folder: File,
        path: String,
    ): Boolean =
        folder.listFiles().orEmpty().any { child ->
            val childPath = "$path/${child.name}"
            if (child.isDirectory) {
                CoreSavesBackup.isCoreSaveFolder(childPath) && hasCoreSaves(child, childPath)
            } else {
                CoreSavesBackup.isCoreSave(childPath, child.length())
            }
        }

    /**
     * Whether a "core:" file or folder may be deleted or renamed: a folder only if everything in it is
     * save data (not "PSP", which also holds PSP system files, or a 3DS folder holding installed titles).
     */
    private fun isCoreRemovable(
        documentId: String,
        file: File,
    ): Boolean {
        val path = documentId.removePrefix(CORE)
        if (path.isEmpty()) return false
        if (!file.isDirectory) return true
        return file.walkTopDown().all { child ->
            val childPath = child.relativeTo(coreRoot()).invariantSeparatorsPath
            if (child.isDirectory) {
                CoreSavesBackup.isCoreSaveFolder(childPath)
            } else {
                CoreSavesBackup.isCoreSave(childPath, child.length())
            }
        }
    }

    private fun createCoreDocument(
        parentId: String,
        mimeType: String,
        displayName: String,
    ): String {
        val parent = coreFile(parentId)
        if (!parent.isDirectory) throw FileNotFoundException(parentId)
        val prefix = parentId.removePrefix(CORE).let { if (it.isEmpty()) "" else "$it/" }
        val isFolder = mimeType == Document.MIME_TYPE_DIR
        val name = uniqueName(parent, validName(displayName))
        val path = prefix + name
        val allowed = if (isFolder) CoreSavesBackup.isCoreSaveFolder(path) else CoreSavesBackup.isCoreSave(path, 0)
        if (!allowed) throw UnsupportedOperationException()
        val file = File(parent, name)
        val created = if (isFolder) file.mkdir() else file.createNewFile()
        if (!created) throw FileNotFoundException(path)
        notifyChanged()
        return CORE + path
    }

    private fun renameCoreDocument(
        documentId: String,
        displayName: String,
    ): String? {
        val file = coreFile(documentId)
        if (!isCoreRemovable(documentId, file)) throw UnsupportedOperationException()
        val path = documentId.removePrefix(CORE)
        val name = validName(displayName)
        if (name == file.name) return null
        val newPath = path.substringBeforeLast('/', "").let { if (it.isEmpty()) name else "$it/$name" }
        val target = File(file.parentFile, name)
        val allowed =
            if (file.isDirectory) {
                CoreSavesBackup.isCoreSaveFolder(newPath)
            } else {
                CoreSavesBackup.isCoreSave(newPath, file.length())
            }
        if (!allowed || target.exists()) throw UnsupportedOperationException()
        if (!file.renameTo(target)) throw FileNotFoundException(documentId)
        notifyChanged()
        return CORE + newPath
    }

    private fun validName(displayName: String): String {
        val name = displayName.trim()
        if (name.isEmpty() || name == "." || name == ".." || name.contains('/') || name.contains('\u0000')) {
            throw UnsupportedOperationException()
        }
        return name
    }

    /** [name], or "name (1).ext"... when it's taken, as Android's own storage does. */
    private fun uniqueName(
        folder: File,
        name: String,
    ): String {
        if (!File(folder, name).exists()) return name
        val base = name.substringBeforeLast('.').ifEmpty { name }
        val extension = if (base == name) "" else "." + name.substringAfterLast('.')
        return (1..999).map { "$base ($it)$extension" }.firstOrNull { !File(folder, it).exists() }
            ?: throw FileNotFoundException(name)
    }

    private fun mimeType(name: String): String =
        MimeTypeMap
            .getSingleton()
            .getMimeTypeFromExtension(name.substringAfterLast('.', "").lowercase())
            ?: "application/octet-stream"

    /** The entry's top folder: nothing is created there. */
    private fun addRoot(result: MatrixCursor) {
        result.newRow().apply {
            add(Document.COLUMN_DOCUMENT_ID, ROOT_DOCUMENT)
            add(Document.COLUMN_DISPLAY_NAME, appContext.getString(R.string.documents_root_title))
            add(Document.COLUMN_MIME_TYPE, Document.MIME_TYPE_DIR)
            add(Document.COLUMN_FLAGS, 0)
            add(Document.COLUMN_SIZE, null)
            add(Document.COLUMN_LAST_MODIFIED, null)
        }
    }

    companion object {
        /**
         * For the game process: forget its remembered NeoBandit subfolders when something changes through
         * the file manager entry (e.g. saves/gba deleted or renamed), so the next save finds them again.
         */
        fun watchFolderChanges(context: Context) {
            val uri = DocumentsContract.buildRootsUri("${context.packageName}.documents")
            val observer =
                object : ContentObserver(null) {
                    override fun onChange(selfChange: Boolean) = DocumentFolder.clearKnownFolders()
                }
            runCatching { context.contentResolver.registerContentObserver(uri, true, observer) }
        }

        private const val ROOT_ID = "neobandit"
        private const val ROOT_DOCUMENT = "root"
        private const val TREE = "tree:"

        /** Core saves in app storage: "core:" then the path inside the app's saves folder. */
        private const val CORE = "core:"

        /** The NeoBandit folder's folders shown. */
        private val MAIN_SHOWN = setOf(MainFolder.SAVES, MainFolder.STATES)

        private const val EDIT_FLAGS = Document.FLAG_SUPPORTS_DELETE or Document.FLAG_SUPPORTS_RENAME

        /** Folders that stay (saves/states): files can be added inside, the folder isn't deleted or renamed. */
        private const val KEPT_FLAGS = Document.FLAG_DIR_SUPPORTS_CREATE
        private const val PASSED_FLAGS =
            Document.FLAG_SUPPORTS_WRITE or Document.FLAG_DIR_SUPPORTS_CREATE or EDIT_FLAGS

        private val ROOT_PROJECTION =
            arrayOf(
                Root.COLUMN_ROOT_ID,
                Root.COLUMN_DOCUMENT_ID,
                Root.COLUMN_TITLE,
                Root.COLUMN_ICON,
                Root.COLUMN_FLAGS,
            )

        private val DOCUMENT_PROJECTION =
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
