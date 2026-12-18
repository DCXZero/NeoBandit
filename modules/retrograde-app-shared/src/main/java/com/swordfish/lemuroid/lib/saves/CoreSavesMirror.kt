package com.swordfish.lemuroid.lib.saves

import android.content.Context
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.lemuroid.lib.storage.DocumentFolder
import com.swordfish.lemuroid.lib.storage.MainFolder
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import timber.log.Timber
import java.io.File

/**
 * Lemuroid-S: keeps a copy of the saves cores write themselves (PSP SAVEDATA, 3DS saves, FBNeo and
 * MAME high scores and NVRAM, DOS, Dreamcast VMUs...) in Lemuroid-S/saves/core-saves, laid out like
 * the app's saves folder (and RetroArch's). Cores can only write to real folders, so they keep
 * writing to app storage; this copies both ways when a game starts and when it closes.
 *
 * Which copy wins goes by what changed since the last copy, not by date: a file placed in the folder
 * by hand (even an older one) replaces the app's copy at the next start, and a save the game wrote
 * replaces the folder's. Only when both changed is the newer one kept. Files are never deleted.
 *
 * Only save data is copied: installed content and system files (3DS titles, PSP SYSTEM, shaders...)
 * stay out, and so does any file over [MAX_FILE_BYTES].
 */
class CoreSavesMirror(
    private val appContext: Context,
    private val directoriesManager: DirectoriesManager,
    private val externalSavesStorage: ExternalSavesStorage,
) {
    private val records by lazy { appContext.getSharedPreferences(PREFS, Context.MODE_PRIVATE) }

    /**
     * Copies changed save files of [coreID] (or, for most cores, every core's) between both places.
     * With [toFolderOnly] (when a game closes: its core may still have files open) nothing is copied
     * into app storage.
     */
    suspend fun sync(
        coreID: CoreID,
        toFolderOnly: Boolean = false,
    ) = withContext(Dispatchers.IO) {
        synchronized(LOCK) {
            runCatching { syncLocked(coreID, toFolderOnly) }.onFailure { Timber.w(it, "Core saves mirror failed") }
        }
    }

    private fun syncLocked(
        coreID: CoreID,
        toFolderOnly: Boolean,
    ) {
        val localRoot = directoriesManager.getSavesDirectory()
        val folderRoot = externalSavesStorage.mainFolder.folder(MainFolder.SAVES, FOLDER) ?: return
        val owned = OWNED_ROOTS[coreID]

        // Paired ignoring case: phone storage ignores it, so "psp/" in the folder is the app's "PSP/".
        val local =
            localFiles(localRoot)
                .filterKeys { inScope(it, owned) }
                .mapKeys { it.key.lowercase() }
        val remote =
            folderFiles(folderRoot, owned)
                .filter { (path, file) -> inScope(path, owned) && isMirrored(path, file.child.size) }
                .mapKeys { it.key.lowercase() }

        val editor = records.edit()
        for (path in local.keys + remote.keys) {
            val localFile = local[path]
            val remoteFile = remote[path]
            runCatching {
                val record = records.getString(path, null)?.let { Record.parse(it) }
                val localStamp = localFile?.let { Stamp(it.length(), it.lastModified()) }
                val remoteStamp = remoteFile?.let { Stamp(it.child.size, it.child.lastModified) }
                val localChanged = localStamp != null && localStamp != record?.local
                val remoteChanged = remoteStamp != null && remoteStamp != record?.remote
                // An empty file is a write cut short (cores truncate before writing): it never replaces
                // the folder's copy, and the folder's copy replaces it at the next start.
                val localEmpty = localStamp?.size == 0L
                val remoteEmpty = remoteStamp?.size == 0L

                val copyToFolder =
                    when {
                        localStamp == null -> false
                        localEmpty -> false
                        remoteEmpty -> true
                        remoteStamp == null -> true
                        localChanged && !remoteChanged -> true
                        localChanged && remoteChanged -> localStamp.modified > remoteStamp.modified
                        else -> false
                    }
                val copyToLocal =
                    !copyToFolder && !toFolderOnly &&
                        remoteStamp != null &&
                        !remoteEmpty &&
                        (
                            localStamp == null ||
                                localEmpty ||
                                (remoteChanged && (!localChanged || remoteStamp.modified > localStamp.modified))
                        )

                when {
                    copyToFolder -> {
                        if (localStamp!!.size > MAX_FILE_BYTES) return@runCatching
                        val realPath = localFile!!.relativeTo(localRoot).invariantSeparatorsPath
                        val written = writeToFolder(folderRoot, realPath, localFile.readBytes())
                        editor.putString(path, Record(localStamp, written).encode())
                    }

                    copyToLocal -> {
                        val data = remoteFile!!.folder.read(remoteFile.child) ?: return@runCatching
                        val target = File(localRoot, remoteFile.path)
                        writeLocal(target, data)
                        editor.putString(
                            path,
                            Record(Stamp(target.length(), target.lastModified()), remoteStamp).encode(),
                        )
                    }

                    !toFolderOnly && localStamp != null && remoteStamp != null && (localChanged || remoteChanged) -> {
                        // Both changed at the same time: nothing is copied, both are remembered as
                        // they are now.
                        editor.putString(path, Record(localStamp, remoteStamp).encode())
                    }
                }
            }.onFailure { Timber.w(it, "Could not mirror $path") }
        }
        editor.commit()
    }

    /** Writes [data] to [path] inside [root] and returns the written file's size and date. */
    private fun writeToFolder(
        root: DocumentFolder,
        path: String,
        data: ByteArray,
    ): Stamp? {
        val parts = path.split('/')
        val folder = root.subFolder(parts.dropLast(1), create = true) ?: return null
        val name = parts.last()
        runCatching { keepBackups(folder, name, data) }.onFailure { Timber.w(it, "No backup of $path") }
        folder.writeSafely(name, data)
        return folder.children()[name]?.let { Stamp(it.size, it.lastModified) }
    }

    /**
     * Keeps the folder's copy of [name] as "<name>.bak1" before [data] replaces it, older backups
     * moving down a place, like battery saves and autosaves: 2 for files up to 5 MB, 1 up to 20 MB,
     * none above. Backups stay in the Lemuroid-S folder only (never copied back or synced).
     */
    private fun keepBackups(
        folder: DocumentFolder,
        name: String,
        data: ByteArray,
    ) {
        val children = folder.children()
        val current = children[name]?.takeIf { it.size > 0 } ?: return
        val keep =
            when {
                current.size <= 5L * 1024 * 1024 -> 2
                current.size <= 20L * 1024 * 1024 -> 1
                else -> 0
            }
        if (keep == 0) return
        val currentData = folder.read(current) ?: return
        if (currentData.contentEquals(data)) return

        fun backup(index: Int) = "$name$BACKUP_SUFFIX$index"
        children[backup(1)]?.let { newest -> if (folder.read(newest)?.contentEquals(currentData) == true) return }
        children[backup(keep)]?.let { folder.deleteFile(it.uri) }
        for (index in keep - 1 downTo 1) {
            val from = children[backup(index)] ?: continue
            val to = backup(index + 1)
            folder.children()[to]?.let { folder.deleteFile(it.uri) }
            // Storage that can't rename copies instead: the old name then goes. If it couldn't do
            // either, the backup stays where it is (and is replaced below).
            if (folder.rename(from, to) && folder.children().containsKey(backup(index))) {
                folder.children()[backup(index)]?.let { folder.deleteFile(it.uri) }
            }
        }
        folder.write(backup(1), currentData, folder.children()[backup(1)])
    }

    private fun writeLocal(
        target: File,
        data: ByteArray,
    ) {
        target.parentFile?.mkdirs()
        val temp = File(target.parentFile, target.name + ".tmp")
        temp.outputStream().use {
            it.write(data)
            it.fd.sync()
        }
        if (!temp.renameTo(target)) {
            temp.delete()
            throw java.io.IOException("Could not write ${target.path}")
        }
    }

    private fun localFiles(root: File): Map<String, File> =
        root
            .walkTopDown()
            .onEnter { dir -> dir == root || isMirroredFolder(dir.relativeTo(root).invariantSeparatorsPath) }
            .filter { it.isFile }
            .associateBy { it.relativeTo(root).invariantSeparatorsPath }
            .filter { (path, file) -> isMirrored(path, file.length()) }

    private class RemoteFile(
        val path: String,
        val folder: DocumentFolder,
        val child: DocumentFolder.Child,
    )

    private fun folderFiles(
        root: DocumentFolder,
        owned: String?,
    ): Map<String, RemoteFile> {
        val result = mutableMapOf<String, RemoteFile>()

        fun walk(
            folder: DocumentFolder,
            prefix: String,
        ) {
            for (child in folder.children().values) {
                val path = prefix + child.name
                if (child.isDirectory) {
                    if (!inScope("$path/", owned) || !isMirroredFolder(path)) continue
                    walk(DocumentFolder(appContext.contentResolver, child.uri), "$path/")
                } else {
                    result[path] = RemoteFile(path, folder, child)
                }
            }
        }
        walk(root, "")
        return result
    }

    private data class Stamp(
        val size: Long,
        val modified: Long,
    )

    private data class Record(
        val local: Stamp?,
        val remote: Stamp?,
    ) {
        fun encode() =
            listOf(local?.size, local?.modified, remote?.size, remote?.modified).joinToString(",") {
                it?.toString()
                    ?: ""
            }

        companion object {
            fun parse(value: String): Record? {
                val parts = value.split(',').map { it.toLongOrNull() }
                if (parts.size != 4) return null

                fun stamp(
                    size: Long?,
                    modified: Long?,
                ) = if (size != null && modified != null) Stamp(size, modified) else null
                return Record(stamp(parts[0], parts[1]), stamp(parts[2], parts[3]))
            }
        }
    }

    companion object {
        /** Lemuroid-S/saves/core-saves. */
        const val FOLDER = "core-saves"

        const val MAX_FILE_BYTES = 50L * 1024 * 1024

        private const val BACKUP_SUFFIX = ".bak"
        private val BACKUP = Regex("""\.bak\d+$""")

        private const val PREFS = "core_saves_mirror"
        private val LOCK = Any()

        /** Cores whose files all sit in one folder of their own: only that folder is looked at for them. */
        private val OWNED_ROOTS =
            mapOf(
                CoreID.PPSSPP to "psp",
                CoreID.CITRA to "azahar",
            )

        private val AZAHAR_SAVES =
            Regex("""^azahar/sdmc/nintendo 3ds/[^/]+/[^/]+/(title/[^/]+/[^/]+/data|extdata)(/|$)""")

        private val SKIPPED_FOLDERS = setOf("cache", "shaders", "shadercache", "textures", "screenshots")

        /**
         * Whether [path] (inside the app's saves folder) is in scope for a core: its own folder for
         * the [owned] ones, every other core's files for the rest.
         */
        private fun inScope(
            path: String,
            owned: String?,
        ): Boolean {
            val top = path.substringBefore('/').lowercase()
            val isFolder = path.contains('/')
            return if (owned != null) {
                isFolder && top == owned
            } else {
                !isFolder || top !in OWNED_ROOTS.values
            }
        }

        /** Whether the folder [path] can hold save data (for walking: parents of save folders count). */
        private fun isMirroredFolder(path: String): Boolean {
            val lower = path.lowercase()
            if (lower.split('/').any { it in SKIPPED_FOLDERS }) return false
            return when {
                lower == "psp" -> true
                lower.startsWith("psp/") -> lower == "psp/savedata" || lower.startsWith("psp/savedata/")
                lower.startsWith("azahar") -> AZAHAR_SAVES.containsMatchIn("$lower/") || isAzaharParent(lower)
                else -> true
            }
        }

        /** "azahar", "azahar/sdmc", ".../title/<high>/<low>"... on the way to the 3DS save folders. */
        private fun isAzaharParent(path: String): Boolean {
            val parts = path.split('/')
            if (parts[0] != "azahar") return false
            if (parts.size == 1) return true
            if (parts[1] != "sdmc") return false
            if (parts.size == 2) return true
            if (parts[2] != "nintendo 3ds") return false
            if (parts.size <= 5) return true
            return when (parts[5]) {
                "title" -> parts.size <= 8
                else -> false
            }
        }

        /**
         * Whether the file [path] (relative to the app's saves folder, "/"-separated) is save data to
         * mirror, at [size] bytes (0 when not known yet).
         */
        fun isMirrored(
            path: String,
            size: Long,
        ): Boolean {
            if (size > MAX_FILE_BYTES) return false
            val lower = path.lowercase()
            val name = lower.substringAfterLast('/')
            if (name.endsWith(".tmp") || BACKUP.containsMatchIn(name)) return false
            // Lemuroid's own battery saves (and their backups) kept here while the Lemuroid-S folder
            // couldn't be reached: they move into the folder by themselves.
            if (!lower.contains('/') && name.contains(".srm")) return false
            val parent = lower.substringBeforeLast('/', "")
            if (parent.isNotEmpty() && !isMirroredFolder(parent)) return false
            return when {
                lower.startsWith("psp/") -> lower.startsWith("psp/savedata/")
                lower.startsWith("azahar/") -> AZAHAR_SAVES.containsMatchIn(lower)
                else -> true
            }
        }
    }
}
