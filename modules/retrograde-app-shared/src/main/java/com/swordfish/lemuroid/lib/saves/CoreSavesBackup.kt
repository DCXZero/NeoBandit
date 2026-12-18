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
 * Lemuroid-S: a backup copy of the saves cores write themselves in app storage (PSP SAVEDATA, 3DS
 * saves, DOS, Dreamcast VMUs...), in Lemuroid-S/saves/core-saves-backup, laid out like the app's
 * saves folder. Those files are only used where they are: the file manager's "Core saves" folder
 * shows them in place (see LemuroidDocumentsProvider), and this copy only goes one way.
 *
 * It's brought back into app storage only when the app has no record of it at all: after Lemuroid-S
 * was installed again or its data cleared. A file deleted in app storage is deleted from the copy.
 * FBNeo and MAME 2003-Plus write straight in the Lemuroid-S folder (see CoreSaveFolders): nothing
 * of theirs is in app storage unless the folder couldn't be used for them.
 *
 * Only save data is copied: installed content and system files (3DS titles, PSP SYSTEM, shaders...)
 * stay out, and so does any file over [MAX_FILE_BYTES].
 */
class CoreSavesBackup(
    private val appContext: Context,
    private val directoriesManager: DirectoriesManager,
    private val externalSavesStorage: ExternalSavesStorage,
) {
    private val records by lazy { appContext.getSharedPreferences(PREFS, Context.MODE_PRIVATE) }

    /**
     * Brings the copy up to date with the save files of [coreID] (or, for most cores, every core's).
     * With [restore] (before a game starts), a fresh install first gets its files back from the copy.
     */
    suspend fun update(
        coreID: CoreID,
        restore: Boolean,
    ) = withContext(Dispatchers.IO) {
        synchronized(LOCK) {
            runCatching { updateLocked(coreID, restore) }.onFailure { Timber.w(it, "Core saves backup failed") }
        }
    }

    private fun updateLocked(
        coreID: CoreID,
        restore: Boolean,
    ) {
        val localRoot = directoriesManager.getSavesDirectory()
        val folderRoot = externalSavesStorage.mainFolder.folder(MainFolder.SAVES, FOLDER) ?: return
        val owned = OWNED_ROOTS[coreID]

        // Never backed up from this install: whatever the copy has (from before) comes back first.
        if (restore && !records.getBoolean(KEY_STARTED, false)) {
            restoreAll(localRoot, folderRoot)
            records.edit().putBoolean(KEY_STARTED, true).commit()
        }

        // Paired ignoring case: phone storage ignores it, so "psp/" in the folder is the app's "PSP/".
        val local =
            localFiles(localRoot)
                .filterKeys { inScope(it, owned) }
                .mapKeys { it.key.lowercase() }
        val recorded =
            records.all.keys
                .filter { it != KEY_STARTED && inScope(it, owned) }
                .toSet()

        val editor = records.edit()
        for ((path, file) in local) {
            runCatching {
                val stamp = Stamp(file.length(), file.lastModified())
                // An empty file is a write cut short (cores truncate before writing): the copy keeps
                // the last good one. Files grown too big stay out (their last copy is kept).
                if (stamp.size == 0L || stamp.size > MAX_FILE_BYTES) return@runCatching
                if (records.getString(path, null) == stamp.encode()) return@runCatching
                val realPath = file.relativeTo(localRoot).invariantSeparatorsPath
                if (writeToFolder(folderRoot, realPath, file.readBytes())) editor.putString(path, stamp.encode())
            }.onFailure { Timber.w(it, "Could not back up $path") }
        }
        // Deleted in app storage (by the game or in the file manager): gone from the copy too. Not
        // when all of them seem gone at once: more likely app storage that couldn't be read.
        val deleted = recorded - local.keys
        if (deleted.size > 1 && deleted.size == recorded.size) {
            Timber.w("Core saves all missing: backup kept")
            editor.commit()
            return
        }
        for (path in deleted) {
            runCatching {
                if (deleteFromFolder(folderRoot, path)) editor.remove(path)
            }.onFailure { Timber.w(it, "Could not remove $path from the backup") }
        }
        editor.commit()
    }

    /** Copies every file of the backup that app storage doesn't have, and records it as backed up. */
    private fun restoreAll(
        localRoot: File,
        folderRoot: DocumentFolder,
    ) {
        val editor = records.edit()
        for ((path, remote) in folderFiles(folderRoot)) {
            runCatching {
                if (!isCoreSave(path, remote.child.size) || remote.child.size == 0L) return@runCatching
                val target = File(localRoot, path)
                if (target.exists()) return@runCatching
                val data = remote.folder.read(remote.child) ?: return@runCatching
                writeLocal(target, data)
                editor.putString(path.lowercase(), Stamp(target.length(), target.lastModified()).encode())
            }.onFailure { Timber.w(it, "Could not restore $path") }
        }
        editor.commit()
    }

    /** Deletes the copy of [path] (and its .bak files). True if nothing of it is left. */
    private fun deleteFromFolder(
        root: DocumentFolder,
        path: String,
    ): Boolean {
        val parts = path.split('/')
        val folder = root.subFolder(parts.dropLast(1), create = false) ?: return true
        val name = parts.last()
        val children = folder.children()
        var ok = true
        for ((childName, child) in children) {
            val lower = childName.lowercase()
            if (lower == name || (lower.startsWith(name + BACKUP_SUFFIX) && BACKUP.containsMatchIn(lower))) {
                if (!folder.deleteFile(child.uri)) ok = false
            }
        }
        return ok
    }

    /** Writes [data] to [path] inside [root], keeping its previous version as a .bak file. */
    private fun writeToFolder(
        root: DocumentFolder,
        path: String,
        data: ByteArray,
    ): Boolean {
        val parts = path.split('/')
        val folder = root.subFolder(parts.dropLast(1), create = true) ?: return false
        val name = parts.last()
        runCatching { keepBackups(folder, name, data) }.onFailure { Timber.w(it, "No backup of $path") }
        folder.writeSafely(name, data)
        return folder.children()[name] != null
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
            .onEnter { dir -> dir == root || isCoreSaveFolder(dir.relativeTo(root).invariantSeparatorsPath) }
            .filter { it.isFile }
            .associateBy { it.relativeTo(root).invariantSeparatorsPath }
            .filter { (path, _) -> isCoreSave(path, 0) }

    private class RemoteFile(
        val path: String,
        val folder: DocumentFolder,
        val child: DocumentFolder.Child,
    )

    private fun folderFiles(root: DocumentFolder): Map<String, RemoteFile> {
        val result = mutableMapOf<String, RemoteFile>()

        fun walk(
            folder: DocumentFolder,
            prefix: String,
        ) {
            for (child in folder.children().values) {
                val path = prefix + child.name
                if (child.isDirectory) {
                    if (!isCoreSaveFolder(path)) continue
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
    ) {
        fun encode() = "$size,$modified"
    }

    companion object {
        /** Lemuroid-S/saves/core-saves-backup. */
        const val FOLDER = "core-saves-backup"

        const val MAX_FILE_BYTES = 50L * 1024 * 1024

        private const val BACKUP_SUFFIX = ".bak"
        private val BACKUP = Regex("""\.bak\d+$""")

        private const val PREFS = "core_saves_backup"

        /** Set once this install has backed up (or restored) anything: no restoring after that. */
        private const val KEY_STARTED = "#started"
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
        fun isCoreSaveFolder(path: String): Boolean {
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
         * back up (and show in the file manager), at [size] bytes (0 when not known yet).
         */
        fun isCoreSave(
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
            if (parent.isNotEmpty() && !isCoreSaveFolder(parent)) return false
            return when {
                lower.startsWith("psp/") -> lower.startsWith("psp/savedata/")
                lower.startsWith("azahar/") -> AZAHAR_SAVES.containsMatchIn(lower)
                else -> true
            }
        }
    }
}
