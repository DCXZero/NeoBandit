package com.swordfish.lemuroid.app.shared.cheats

import android.content.Context
import android.net.Uri
import com.swordfish.lemuroid.common.kotlin.writeBytesAtomic
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.storage.DocumentFolder
import com.swordfish.lemuroid.lib.storage.MainFolder
import okhttp3.OkHttpClient
import okhttp3.Request
import timber.log.Timber
import java.io.File
import java.io.IOException
import java.util.concurrent.TimeUnit

/**
 * Lemuroid-S: each game's cheats, kept like RetroArch's in Lemuroid-S/cheats/<system>/<game>.cht (the
 * same system folder names as saves, states and covers). The first time a game's cheats are asked for,
 * its file is downloaded from libretro's cheat database (libretro-database on GitHub, CC BY-SA 4.0) and
 * saved there; cheats the user adds go in the same file.
 *
 * Without the Lemuroid-S folder, the files are kept in the app's own storage instead.
 */
class CheatStore(
    private val appContext: Context,
) {
    sealed class Result {
        data class Found(
            val cheats: List<Cheat>,
        ) : Result()

        /** The game's cheats are in the database, but couldn't be downloaded (no connection...). */
        object DownloadFailed : Result()

        /**
         * Lemuroid-S: the game's cheat file may be there but couldn't be read: nothing may be
         * written over it (the user's own cheats would be lost).
         */
        object Unreadable : Result()
    }

    private val httpClient by lazy {
        OkHttpClient
            .Builder()
            .connectTimeout(TIMEOUT_SECONDS, TimeUnit.SECONDS)
            .readTimeout(TIMEOUT_SECONDS, TimeUnit.SECONDS)
            .build()
    }

    /** [game]'s cheats: from its file, or downloaded first. Blocks: call it off the main thread. */
    fun load(game: Game): Result {
        val system = systemOf(game) ?: return Result.Found(emptyList())
        when (val local = readLocal(system, game)) {
            is Local.Found -> return Result.Found(ChtFile.parse(local.text))

            // Lemuroid-S: the file may be there: never download or write over it.
            Local.Unreadable -> return Result.Unreadable

            Local.Missing -> Unit
        }
        val sources = CheatIndex.match(appContext, system.libretroFullName, game.title)
        if (sources.isEmpty()) return Result.Found(emptyList())
        val cheats = download(system, sources) ?: return Result.DownloadFailed
        writeLocal(system, game, cheats)
        return Result.Found(cheats)
    }

    /**
     * Downloads [game]'s cheats if they're in the database and not on the device yet. Returns true when
     * a file was downloaded. For "Download resources".
     */
    fun downloadIfMissing(game: Game): Boolean {
        val system = systemOf(game) ?: return false
        if (!supports(system)) return false
        // Lemuroid-S: only when surely missing: a file that couldn't be read isn't downloaded over.
        if (readLocal(system, game) != Local.Missing) return false
        val sources = CheatIndex.match(appContext, system.libretroFullName, game.title)
        if (sources.isEmpty()) return false
        val cheats = download(system, sources) ?: return false
        writeLocal(system, game, cheats)
        return true
    }

    /** Adds a cheat typed by the user to [game]'s file. Returns the new list. */
    fun addCustom(
        game: Game,
        cheat: Cheat,
        current: List<Cheat>,
    ): List<Cheat> {
        val system = systemOf(game) ?: return current
        val updated = current + cheat.copy(custom = true)
        writeLocal(system, game, updated)
        return updated
    }

    /**
     * Adds the cheats of an imported file to [game]'s file, as the user's own (they can be deleted).
     * Codes the game already has are skipped. Returns the new list and how many were added.
     */
    fun importCheats(
        game: Game,
        imported: List<Cheat>,
        current: List<Cheat>,
    ): Pair<List<Cheat>, Int> {
        val system = systemOf(game) ?: return current to 0
        val known = current.map { normalizedCode(it.code) }.toMutableSet()
        val added = imported.filter { known.add(normalizedCode(it.code)) }.map { it.copy(custom = true) }
        if (added.isEmpty()) return current to 0
        val updated = current + added
        writeLocal(system, game, updated)
        return updated to added.size
    }

    /** [game]'s cheats as a RetroArch .cht file, for "Export". */
    fun export(cheats: List<Cheat>): ByteArray = ChtFile.write(cheats).toByteArray(Charsets.UTF_8)

    /** File name for exporting [game]'s cheats, like RetroArch's. */
    fun exportFileName(game: Game): String = fileName(game)

    /**
     * Removes cheats. One from the database comes back with [restoreDatabase]; one the user added or
     * imported is gone for good. Returns the new list.
     */
    fun remove(
        game: Game,
        cheats: Collection<Cheat>,
        current: List<Cheat>,
    ): List<Cheat> {
        val system = systemOf(game) ?: return current
        val ids = cheats.map { it.key to it.custom }.toSet()
        val updated = current.filterNot { (it.key to it.custom) in ids }
        writeLocal(system, game, updated)
        return updated
    }

    /** Replaces [old] with [edited] (same place in the list). Returns the new list. */
    fun edit(
        game: Game,
        old: Cheat,
        edited: Cheat,
        current: List<Cheat>,
    ): List<Cheat> {
        val system = systemOf(game) ?: return current
        val updated = current.map { if (it.key == old.key && it.custom == old.custom) edited else it }
        writeLocal(system, game, updated)
        return updated
    }

    /** Pins [cheats] to the top of their section, or unpins them. Returns the new list. */
    fun setPinned(
        game: Game,
        cheats: Collection<Cheat>,
        pinned: Boolean,
        current: List<Cheat>,
    ): List<Cheat> {
        val system = systemOf(game) ?: return current
        val ids = cheats.map { it.key to it.custom }.toSet()
        val updated = current.map { if ((it.key to it.custom) in ids) it.copy(pinned = pinned) else it }
        writeLocal(system, game, updated)
        return updated
    }

    /** Whether libretro's database has cheats for [game] (so they can be restored). Blocks. */
    fun hasDatabaseCheats(game: Game): Boolean {
        val system = systemOf(game) ?: return false
        return CheatIndex.match(appContext, system.libretroFullName, game.title).isNotEmpty()
    }

    /**
     * Downloads [game]'s cheats from the database again: deleted ones come back, in the database's
     * order, and pinned ones stay pinned. The user's own cheats aren't touched. Returns the new list
     * and how many cheats came back, or null if the download failed. Blocks.
     */
    fun restoreDatabase(
        game: Game,
        current: List<Cheat>,
    ): Pair<List<Cheat>, Int>? {
        val system = systemOf(game) ?: return null
        val sources = CheatIndex.match(appContext, system.libretroFullName, game.title)
        if (sources.isEmpty()) return current to 0
        val downloaded = download(system, sources) ?: return null
        val existing = current.filter { !it.custom }.associateBy { normalizedCode(it.code) }
        val restored = downloaded.map { cheat -> existing[normalizedCode(cheat.code)] ?: cheat }
        val restoredCodes = restored.map { normalizedCode(it.code) }.toSet()
        // Database cheats from an older version of the file that aren't in the database any more stay.
        val kept = current.filter { !it.custom && normalizedCode(it.code) !in restoredCodes }
        val added = restored.count { normalizedCode(it.code) !in existing }
        val updated = current.filter { it.custom } + restored + kept
        writeLocal(system, game, updated)
        return updated to added
    }

    private fun systemOf(game: Game): GameSystem? = runCatching { GameSystem.findById(game.systemId) }.getOrNull()

    private fun download(
        system: GameSystem,
        sources: List<String>,
    ): List<Cheat>? {
        val merged = LinkedHashMap<String, Cheat>()
        var anyDownloaded = false
        for (name in sources) {
            // Lemuroid-S: one source failing (not missing) fails the whole download, so a partial list
            // isn't saved as if it were complete (it would never be downloaded again).
            val text =
                when (val fetched = fetch(system.libretroFullName, name)) {
                    Fetched.Missing -> continue
                    Fetched.Failed -> return null
                    is Fetched.Text -> fetched.text
                }
            anyDownloaded = true
            for (cheat in ChtFile.parse(text)) {
                // The same code from two files (e.g. "(USA)" and "(USA, Europe)") is shown once.
                merged.putIfAbsent(normalizedCode(cheat.code), cheat.copy(custom = false))
            }
        }
        return if (anyDownloaded) merged.values.toList() else null
    }

    private sealed class Fetched {
        class Text(
            val text: String,
        ) : Fetched()

        object Missing : Fetched()

        object Failed : Fetched()
    }

    private fun fetch(
        systemFolder: String,
        name: String,
    ): Fetched {
        val url = "$DATABASE_URL/${Uri.encode(systemFolder)}/${Uri.encode("$name.cht")}"
        return runCatching {
            httpClient.newCall(Request.Builder().url(url).build()).execute().use { response ->
                if (response.code == HTTP_NOT_FOUND) return@use Fetched.Missing
                if (!response.isSuccessful) throw IOException("HTTP ${response.code}")
                val text = response.body.string()
                // A Wi-Fi login page answered with "OK" isn't a cheat file.
                if (!text.contains("cheat0_")) throw IOException("Not a cheat file")
                Fetched.Text(text)
            }
        }.onFailure { Timber.w(it, "Could not download cheats $name") }.getOrDefault(Fetched.Failed)
    }

    private fun normalizedCode(code: String): String = code.uppercase().replace(" ", "")

    private fun fileName(game: Game): String = game.title.replace(FORBIDDEN_CHARACTERS, "_").trim() + EXTENSION

    /** Lemuroid-S/cheats/<system>; only created when a file is written ([create]). */
    private fun mainFolder(
        system: GameSystem,
        create: Boolean = false,
    ): DocumentFolder? =
        MainFolder(
            appContext,
        ).folder(MainFolder.CHEATS, MainFolder.SYSTEM_FOLDERS[system.id] ?: system.id.dbname, create = create)

    private fun mainFolderIsSet(): Boolean = MainFolder(appContext).isSet()

    private fun localFile(
        system: GameSystem,
        game: Game,
    ): File =
        File(File(File(appContext.getExternalFilesDir(null), MainFolder.CHEATS), system.id.dbname), fileName(game))

    private sealed class Local {
        class Found(
            val text: String,
        ) : Local()

        object Missing : Local()

        /** Couldn't be read (e.g. the Lemuroid-S folder didn't answer): it may exist. */
        object Unreadable : Local()
    }

    private fun readLocal(
        system: GameSystem,
        game: Game,
    ): Local {
        // Lemuroid-S: a list saved in app storage (before the Lemuroid-S folder was chosen, or while
        // it couldn't be written) is the newest one: it's removed once the folder copy is written.
        // A folder copy written after it wins (the app-storage copy couldn't be removed then).
        if (mainFolderIsSet()) {
            val file = localFile(system, game)
            if (file.exists()) {
                val folderTime =
                    runCatching { mainFolder(system, create = false)?.children()?.get(fileName(game))?.lastModified }
                        .getOrNull()
                if (folderTime == null || folderTime <= file.lastModified()) {
                    runCatching { return Local.Found(file.readText()) }
                } else {
                    file.delete()
                }
            }
        }
        return readFolderOrLocal(system, game)
    }

    private fun readFolderOrLocal(
        system: GameSystem,
        game: Game,
    ): Local =
        runCatching {
            if (!mainFolderIsSet()) {
                val file = localFile(system, game)
                return@runCatching if (file.exists()) Local.Found(file.readText()) else Local.Missing
            }
            // Not through mainFolder(), which hides errors: a folder that failed to list isn't missing.
            val root = MainFolder(appContext).getRoot() ?: return@runCatching Local.Unreadable
            val systemFolder = MainFolder.SYSTEM_FOLDERS[system.id] ?: system.id.dbname
            // No cheats folder for the system yet: no file.
            val folder =
                root.subFolder(listOf(MainFolder.CHEATS, systemFolder), create = false)
                    ?: return@runCatching Local.Missing
            val bytes = folder.read(fileName(game))
            if (bytes != null) {
                Local.Found(bytes.toString(Charsets.UTF_8))
            } else if (fileName(game) in folder.children()) {
                Local.Unreadable
            } else {
                Local.Missing
            }
        }.getOrElse {
            Timber.w(it, "Could not read cheats of ${game.title}")
            Local.Unreadable
        }

    private fun writeLocal(
        system: GameSystem,
        game: Game,
        cheats: List<Cheat>,
    ) {
        val bytes = ChtFile.write(cheats).toByteArray(Charsets.UTF_8)
        val folder = if (mainFolderIsSet()) runCatching { mainFolder(system, create = true) }.getOrNull() else null
        val savedInFolder =
            folder != null &&
                runCatching {
                    folder.writeSafely(fileName(game), bytes)
                    // Saved in the folder: an app-storage copy would no longer be current.
                    localFile(system, game).delete()
                }.onFailure { Timber.w(it, "Could not save cheats of ${game.title} in the folder") }.isSuccess
        // Lemuroid-S: when the folder couldn't be written, the list is kept in app storage
        // (it used to be lost).
        if (!savedInFolder) {
            runCatching { localFile(system, game).apply { parentFile?.mkdirs() }.writeBytesAtomic(bytes) }
                .onFailure { Timber.w(it, "Could not save cheats of ${game.title}") }
        }
    }

    companion object {
        private const val DATABASE_URL = "https://raw.githubusercontent.com/libretro/libretro-database/master/cht"
        private const val EXTENSION = ".cht"
        private const val TIMEOUT_SECONDS = 20L
        private const val HTTP_NOT_FOUND = 404
        private val FORBIDDEN_CHARACTERS = Regex("[&*/:`<>?\\\\|\"]")

        /**
         * Cores that really apply cheats (their retro_cheat_set does something; in the others it's
         * empty). Checked in the core libraries of the cores snapshot (CoresRelease.VERSION).
         */
        private val CORES_WITH_CHEATS =
            setOf(
                CoreID.FCEUMM,
                CoreID.SNES9X,
                CoreID.GAMBATTE,
                CoreID.MGBA,
                CoreID.MUPEN64_PLUS_NEXT,
                CoreID.MELONDS,
                CoreID.GENESIS_PLUS_GX,
                CoreID.PICODRIVE,
                CoreID.PCSX_REARMED,
                CoreID.PPSSPP,
                CoreID.MEDNAFEN_PCE_FAST,
                CoreID.MEDNAFEN_WSWAN,
            )

        fun supports(coreID: CoreID): Boolean = coreID in CORES_WITH_CHEATS

        fun supports(system: GameSystem): Boolean = supports(system.systemCoreConfigs.first().coreID)
    }
}
