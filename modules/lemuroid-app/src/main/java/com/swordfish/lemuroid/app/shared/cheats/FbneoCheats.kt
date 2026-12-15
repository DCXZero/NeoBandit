package com.swordfish.lemuroid.app.shared.cheats

import android.content.Context
import com.swordfish.lemuroid.app.shared.library.FbneoRomsets
import com.swordfish.lemuroid.common.kotlin.writeBytesAtomic
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.lemuroid.lib.storage.LowStorage
import com.swordfish.libretrodroid.Variable
import okhttp3.OkHttpClient
import okhttp3.Request
import timber.log.Timber
import java.io.File
import java.io.IOException
import java.util.concurrent.TimeUnit
import java.util.zip.ZipEntry
import java.util.zip.ZipFile

/**
 * Lemuroid-S: FBNeo's own cheats. The core ignores the usual libretro cheat codes: it reads the game's
 * cheat file (system/fbneo/cheats/<romset>.ini) when the game loads and offers each cheat as a core
 * option ("fbneo-cheat-..."). The files come from FBNeo's cheat repository: after a library scan,
 * from Download resources (the whole collection at once for many games) or while the game loads; the
 * in-game Cheats page lists those options and changes them.
 */
object FbneoCheats {
    /** One cheat: off (its first value) or one of its other values. */
    data class Option(
        val key: String,
        val name: String,
        /** Values as the core knows them ("1 - Enabled"), the first one being off. */
        val values: List<String>,
    ) {
        /** A plain on/off cheat, shown as a switch. */
        val isSwitch: Boolean get() = values.size == 2

        fun label(value: String): String = value.substringAfter(" - ", value)
    }

    fun supports(coreID: CoreID) = coreID == CoreID.FBNEO

    /** Whether [game] runs on FBNeo. */
    fun supports(game: Game) =
        runCatching {
            supports(
                GameSystem
                    .findById(game.systemId)
                    .systemCoreConfigs
                    .first()
                    .coreID,
            )
        }.getOrDefault(false)

    /**
     * Whether [game]'s cheats are on the device: its own file, or its parent's (FBNeo uses a parent's
     * file for a clone without one).
     */
    fun isDownloaded(
        context: Context,
        game: Game,
    ): Boolean {
        val romset = romset(game) ?: return false
        return hasFile(cheatsFolder(context), romset, parentOf(context, romset))
    }

    /**
     * Gets [game]'s cheat file into the core's folder if it isn't there yet (or its parent's, for a
     * clone without one), with the files it includes (a clone's file can be just `include "parent"`):
     * from the kept archive of all FBNeo cheats if there is one, otherwise downloaded on its own. Games
     * without cheats are remembered for 30 days, failed downloads for an hour, so loading a game isn't
     * slowed down each time; [explicit] (Download resources) asks again anyway. Returns true when a file
     * was added. Blocks: call it off the main thread. Throws only when the storage is full.
     */
    fun downloadIfMissing(
        context: Context,
        game: Game,
        explicit: Boolean = false,
    ): Boolean {
        val romset = romset(game) ?: return false
        val folder = cheatsFolder(context)
        val parent = parentOf(context, romset)
        // A clone with its parent's file may still have its own (FBNeo prefers it): look for it too.
        if (hasOwnFile(folder, romset)) return false
        val missingMarker = marker(context, romset, MISSING_SUFFIX)
        val failedMarker = marker(context, romset, FAILED_SUFFIX)
        if (!explicit &&
            (isRecent(missingMarker, MISSING_RETRY_MILLIS) || isRecent(failedMarker, FAILED_RETRY_MILLIS))
        ) {
            return false
        }
        return guardStorage(romset) {
            val archiveFile = archiveFile(context)
            val archive = keptArchive(context)
            // An old kept archive may lack newer files: those are asked for online.
            val archiveStale = archive != null && isStale(archiveFile)
            val source: (String) -> Fetch =
                if (archive != null) {
                    { name -> archive.read(name).let { if (it is Fetch.NotFound && archiveStale) fetch(name) else it } }
                } else {
                    { name -> fetch(name) }
                }
            try {
                when (val result = obtain(folder, romset, parent, source)) {
                    is Fetch.Found -> {
                        failedMarker.delete()
                        result.added
                    }

                    Fetch.NotFound -> {
                        touch(missingMarker)
                        false
                    }

                    Fetch.Failed -> {
                        touch(failedMarker)
                        false
                    }
                }
            } finally {
                archive?.close()
            }
        }
    }

    /**
     * Download resources, many FBNeo games missing their cheats: downloads FBNeo's whole cheat
     * collection once (about 5 MB, refreshed when older than [ARCHIVE_MAX_AGE_MILLIS]) and takes the
     * files of [games] from it. The archive is kept while the storage has plenty of room, so games
     * added later get their cheats without downloading. Returns how many games got cheats, or null when
     * the archive couldn't be downloaded (the caller downloads them one by one instead).
     */
    fun downloadFromArchive(
        context: Context,
        games: List<Game>,
    ): Int? {
        val file = archiveFile(context)
        // A failed refresh keeps using the archive already there.
        if (isStale(file) && !downloadArchive(file) && !file.exists()) return null
        val archive = runCatching { Archive(file) }.getOrNull() ?: return null
        val folder = cheatsFolder(context)
        var added = 0
        try {
            for (game in games) {
                val romset = romset(game) ?: continue
                val parent = parentOf(context, romset)
                if (hasOwnFile(folder, romset)) continue
                val gotCheats =
                    guardStorage(romset) {
                        when (val result = obtain(folder, romset, parent, archive::read)) {
                            is Fetch.Found -> {
                                result.added
                            }

                            Fetch.NotFound -> {
                                touch(marker(context, romset, MISSING_SUFFIX))
                                false
                            }

                            // A read error isn't "no cheats": try again soon, not in 30 days.
                            Fetch.Failed -> {
                                touch(marker(context, romset, FAILED_SUFFIX))
                                false
                            }
                        }
                    }
                if (gotCheats) added++
            }
        } finally {
            archive.close()
            // Kept only while the storage has plenty of room (also when it just filled up).
            if (LowStorage.freeBytes(context) < KEEP_ARCHIVE_MIN_FREE_BYTES) file.delete()
        }
        return added
    }

    /**
     * Saves [romset]'s cheat file from [source], or else its [parent]'s (which FBNeo then uses).
     * Found: a file was saved; NotFound: neither has one; Failed: couldn't tell.
     */
    private fun obtain(
        folder: File,
        romset: String,
        parent: String?,
        source: (String) -> Fetch,
    ): Fetch {
        val own = source(romset)
        if (own is Fetch.Found) {
            return if (save(
                    folder,
                    romset,
                    own.bytes,
                    source,
                    depth = 0,
                )
            ) {
                Fetch.Found(own.bytes, added = true)
            } else {
                Fetch.Failed
            }
        }
        if (own is Fetch.Failed || parent == null) return own
        // The parent's file is already there: FBNeo uses it, nothing to add.
        if (File(folder, "$parent.ini").exists()) return Fetch.NotFound
        val parentFile = source(parent)
        if (parentFile is Fetch.Found) {
            return if (save(folder, parent, parentFile.bytes, source, depth = 0)) {
                Fetch.Found(parentFile.bytes, added = true)
            } else {
                Fetch.Failed
            }
        }
        return parentFile
    }

    private fun hasOwnFile(
        folder: File,
        romset: String,
    ) = File(folder, "$romset.ini").exists()

    private fun isStale(file: File) =
        !file.exists() || System.currentTimeMillis() - file.lastModified() > ARCHIVE_MAX_AGE_MILLIS

    private fun hasFile(
        folder: File,
        romset: String,
        parent: String?,
    ) = File(folder, "$romset.ini").exists() || (parent != null && File(folder, "$parent.ini").exists())

    private fun parentOf(
        context: Context,
        romset: String,
    ): String? = FbneoRomsets.parentOf(context, romset)?.takeIf { isValidName(it) }

    private fun downloadArchive(file: File): Boolean =
        try {
            val request = Request.Builder().url(ARCHIVE_URL).build()
            archiveClient.newCall(request).execute().use { response ->
                val body = response.body
                if (!response.isSuccessful) return@use false
                val temp = archivePartFile(file)
                temp.outputStream().use { body.byteStream().copyTo(it) }
                // Only a real archive of cheat files replaces the kept one.
                val valid = runCatching { Archive(temp).use { it.size > MIN_ARCHIVE_FILES } }.getOrDefault(false)
                if (valid) temp.renameTo(file) else temp.delete()
                valid
            }
        } catch (e: IOException) {
            // A half-written download (full storage, lost connection) only takes room.
            archivePartFile(file).delete()
            if (LowStorage.isCause(e)) throw e
            Timber.w(e, "Could not download FBNeo cheats archive")
            false
        }

    private fun archivePartFile(file: File) = File(file.parentFile, file.name + ".part")

    private fun keptArchive(context: Context): Archive? =
        archiveFile(context).takeIf { it.exists() }?.let { runCatching { Archive(it) }.getOrNull() }

    private fun archiveFile(context: Context) = File(context.filesDir, ARCHIVE_NAME)

    /** FBNeo's cheat collection as downloaded from GitHub: the files under "cheats/", by name. */
    private class Archive(
        file: File,
    ) : AutoCloseable {
        private val zip = ZipFile(file)
        private val entries: Map<String, ZipEntry> =
            zip
                .entries()
                .asSequence()
                .filter { !it.isDirectory && it.name.contains("/cheats/") && it.name.endsWith(".ini") }
                .associateBy { it.name.substringAfterLast('/').removeSuffix(".ini") }

        val size: Int get() = entries.size

        fun read(name: String): Fetch {
            val entry = entries[name] ?: return Fetch.NotFound
            return runCatching { zip.getInputStream(entry).use { it.readBytes() } }
                .map { Fetch.Found(it) }
                .getOrDefault(Fetch.Failed)
        }

        override fun close() = zip.close()
    }

    private sealed interface Fetch {
        class Found(
            val bytes: ByteArray,
            /** Whether a file was saved (set by [obtain]). */
            val added: Boolean = false,
        ) : Fetch

        object NotFound : Fetch

        object Failed : Fetch
    }

    /** Downloads one cheat file; an answer that isn't one (a Wi-Fi login page...) is a failure. */
    private fun fetch(name: String): Fetch =
        try {
            val request = Request.Builder().url("$DATABASE_URL$name.ini").build()
            httpClient.newCall(request).execute().use { response ->
                when {
                    response.isSuccessful -> {
                        val bytes = response.body.bytes()
                        if (CHEAT_FILE.containsMatchIn(String(bytes, Charsets.ISO_8859_1))) {
                            Fetch.Found(bytes)
                        } else {
                            Fetch.Failed
                        }
                    }

                    response.code == HTTP_NOT_FOUND -> {
                        Fetch.NotFound
                    }

                    else -> {
                        Fetch.Failed
                    }
                }
            }
        } catch (e: IOException) {
            Timber.w(e, "Could not download FBNeo cheats $name")
            Fetch.Failed
        }

    /**
     * Saves a file after the files it includes, so a game's file is only there once complete. Returns
     * false (saving nothing) when an included file couldn't be got: a clone's file that is only
     * `include "parent"` would give no cheats, and would stop them from being looked for again.
     */
    private fun save(
        folder: File,
        name: String,
        bytes: ByteArray,
        source: (String) -> Fetch,
        depth: Int,
    ): Boolean {
        if (depth < MAX_INCLUDE_DEPTH) {
            val missing =
                INCLUDE
                    .findAll(String(bytes, Charsets.ISO_8859_1))
                    .map { it.groupValues[1] }
                    .filter {
                        isValidName(
                            it,
                        ) && !File(folder, "$it.ini").exists() && !File(folder, "$it.dat").exists()
                    }.toList()
            for (included in missing) {
                val fetched = source(included) as? Fetch.Found ?: return false
                if (!save(folder, included, fetched.bytes, source, depth + 1)) return false
            }
        }
        folder.mkdirs()
        File(folder, "$name.ini").writeBytesAtomic(bytes)
        return true
    }

    /** Runs [block]; a full storage is passed on (to be reported), other write errors are logged. */
    private fun guardStorage(
        romset: String,
        block: () -> Boolean,
    ): Boolean =
        try {
            block()
        } catch (e: IOException) {
            if (LowStorage.isCause(e)) throw e
            Timber.w(e, "Could not save FBNeo cheats of $romset")
            false
        }

    private fun marker(
        context: Context,
        romset: String,
        suffix: String,
    ) = File(File(context.cacheDir, MARKERS_FOLDER), romset + suffix)

    private fun isRecent(
        file: File,
        millis: Long,
    ) = System.currentTimeMillis() - file.lastModified() < millis

    private fun touch(file: File) {
        runCatching {
            file.parentFile?.mkdirs()
            file.writeText("")
            file.setLastModified(System.currentTimeMillis())
        }
    }

    /** The cheats among the core's options, in the file's order. */
    fun parse(variables: Array<Variable>): List<Option> =
        variables
            .filter { it.key?.startsWith(KEY_PREFIX) == true }
            .mapNotNull { variable ->
                val key = variable.key ?: return@mapNotNull null
                val description = variable.description ?: return@mapNotNull null
                val separator = description.indexOf("; ")
                if (separator < 0) return@mapNotNull null
                val name = description.substring(0, separator).replace(NAME_PREFIX, "").trim()
                // The core lists its default first; every value starts with its number ("0 - Disabled").
                val values =
                    description
                        .substring(separator + 2)
                        .split("|")
                        .sortedBy { it.substringBefore(" - ").trim().toIntOrNull() ?: Int.MAX_VALUE }
                if (values.size < 2) return@mapNotNull null
                Option(key, name, values)
            }.sortedBy {
                it.key
                    .removePrefix(KEY_PREFIX)
                    .substringBefore("-")
                    .toIntOrNull() ?: Int.MAX_VALUE
            }

    private fun romset(game: Game): String? =
        game.fileName
            .substringBeforeLast('.')
            .takeIf { isValidName(it) }

    private fun isValidName(name: String) =
        name.isNotBlank() && name.all { it.isLetterOrDigit() || it == '_' || it == '-' }

    private fun cheatsFolder(context: Context) =
        File(File(DirectoriesManager(context).getSystemDirectory(), "fbneo"), "cheats")

    private val archiveClient by lazy {
        OkHttpClient
            .Builder()
            .connectTimeout(15, TimeUnit.SECONDS)
            .readTimeout(30, TimeUnit.SECONDS)
            .build()
    }

    private val httpClient by lazy {
        // Short: this runs while the game loads.
        OkHttpClient
            .Builder()
            .connectTimeout(4, TimeUnit.SECONDS)
            .readTimeout(6, TimeUnit.SECONDS)
            .callTimeout(10, TimeUnit.SECONDS)
            .build()
    }

    private const val DATABASE_URL = "https://raw.githubusercontent.com/finalburnneo/FBNeo-cheats/master/cheats/"
    private const val KEY_PREFIX = "fbneo-cheat-"
    private val NAME_PREFIX = Regex("^\\[Cheat]\\[[^]]*]\\s*")
    private const val ARCHIVE_URL = "https://github.com/finalburnneo/FBNeo-cheats/archive/refs/heads/master.zip"
    private const val ARCHIVE_NAME = "fbneo-cheats.zip"
    private const val ARCHIVE_MAX_AGE_MILLIS = 30L * 24 * 60 * 60 * 1000
    private const val MIN_ARCHIVE_FILES = 1000
    private const val KEEP_ARCHIVE_MIN_FREE_BYTES = 2L * 1024 * 1024 * 1024

    /** With this many FBNeo games missing cheats, Download resources takes the whole archive. */
    const val ARCHIVE_THRESHOLD = 15
    private const val MARKERS_FOLDER = "fbneo-cheats-missing"
    private const val MISSING_SUFFIX = ""
    private const val FAILED_SUFFIX = ".failed"
    private const val MISSING_RETRY_MILLIS = 30L * 24 * 60 * 60 * 1000
    private const val FAILED_RETRY_MILLIS = 60L * 60 * 1000
    private const val HTTP_NOT_FOUND = 404
    private const val MAX_INCLUDE_DEPTH = 2
    private val CHEAT_FILE = Regex("^\\s*(cheat|include)\\s*\"", setOf(RegexOption.IGNORE_CASE, RegexOption.MULTILINE))
    private val INCLUDE = Regex("^\\s*include\\s*\"([^\"]+)\"", setOf(RegexOption.IGNORE_CASE, RegexOption.MULTILINE))
}

/**
 * Lemuroid-S: the FBNeo cheats of the game being played, shared by the game and its menu (the same
 * process). The game fills it when the menu opens; the menu changes values, and the game sends the
 * changed ones to the core when the menu closes.
 */
object FbneoCheatSession {
    private var options: List<FbneoCheats.Option> = emptyList()
    private val values = HashMap<String, String>()
    private val changed = HashSet<String>()

    @Synchronized
    fun load(variables: Array<Variable>) {
        options = FbneoCheats.parse(variables)
        values.clear()
        changed.clear()
        variables.forEach { variable ->
            val key = variable.key ?: return@forEach
            if (options.any { it.key == key }) values[key] = variable.value.orEmpty()
        }
    }

    @Synchronized
    fun clear() {
        options = emptyList()
        values.clear()
        changed.clear()
    }

    @Synchronized
    fun options(): List<FbneoCheats.Option> = options

    @Synchronized
    fun value(option: FbneoCheats.Option): String =
        values[option.key]?.takeIf { it in option.values } ?: option.values.first()

    @Synchronized
    fun setValue(
        option: FbneoCheats.Option,
        value: String,
    ) {
        values[option.key] = value
        changed.add(option.key)
    }

    /** The values changed in the menu, to send to the core; forgotten once taken. */
    @Synchronized
    fun takeChanges(): List<Variable> {
        val result = changed.mapNotNull { key -> values[key]?.let { Variable(key, it) } }
        changed.clear()
        return result
    }
}
