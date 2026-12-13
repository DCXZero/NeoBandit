package com.swordfish.lemuroid.app.shared.cheats

import android.content.Context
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

/**
 * Lemuroid-S: FBNeo's own cheats. The core ignores the usual libretro cheat codes: it reads the game's
 * cheat file (system/fbneo/cheats/<romset>.ini) when the game loads and offers each cheat as a core
 * option ("fbneo-cheat-..."). The file is downloaded from FBNeo's cheat repository while the game
 * loads; the in-game Cheats page lists those options and changes them.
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
     * Downloads [game]'s cheat file into the core's folder if it isn't there yet, with the files it
     * includes (a clone's file can be just `include "parent"`). Games without one are remembered for a
     * while, so their loading isn't slowed down each time; [ignoreMissingMarker] (Download resources)
     * asks again anyway. Returns true when a file was downloaded. Blocks: call it off the main thread.
     * Throws only when the storage is full.
     */
    fun downloadIfMissing(
        context: Context,
        game: Game,
        ignoreMissingMarker: Boolean = false,
    ): Boolean {
        val romset = romset(game) ?: return false
        val folder = cheatsFolder(context)
        if (File(folder, "$romset.ini").exists()) return false
        val missingMarker = File(File(context.cacheDir, MISSING_FOLDER), romset)
        val recentlyMissing = System.currentTimeMillis() - missingMarker.lastModified() < MISSING_RETRY_MILLIS
        if (!ignoreMissingMarker && recentlyMissing) return false
        return try {
            when (val result = fetch(romset)) {
                is Fetch.Found -> {
                    save(folder, romset, result.bytes, depth = 0)
                    true
                }

                Fetch.NotFound -> {
                    missingMarker.parentFile?.mkdirs()
                    missingMarker.writeText("")
                    missingMarker.setLastModified(System.currentTimeMillis())
                    false
                }

                Fetch.Failed -> {
                    false
                }
            }
        } catch (e: IOException) {
            if (LowStorage.isCause(e)) throw e
            Timber.w(e, "Could not save FBNeo cheats of $romset")
            false
        }
    }

    private sealed interface Fetch {
        class Found(
            val bytes: ByteArray,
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
                        val bytes = response.body?.bytes()
                        if (bytes != null && CHEAT_FILE.containsMatchIn(String(bytes, Charsets.ISO_8859_1))) {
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

    /** Saves a file after the files it includes, so a game's file is only there once complete. */
    private fun save(
        folder: File,
        name: String,
        bytes: ByteArray,
        depth: Int,
    ) {
        if (depth < MAX_INCLUDE_DEPTH) {
            INCLUDE
                .findAll(String(bytes, Charsets.ISO_8859_1))
                .map { it.groupValues[1] }
                .filter { isValidName(it) && !File(folder, "$it.ini").exists() && !File(folder, "$it.dat").exists() }
                .toList()
                .forEach { included ->
                    (fetch(included) as? Fetch.Found)?.let { save(folder, included, it.bytes, depth + 1) }
                }
        }
        folder.mkdirs()
        File(folder, "$name.ini").writeBytesAtomic(bytes)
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
    private const val MISSING_FOLDER = "fbneo-cheats-missing"
    private const val MISSING_RETRY_MILLIS = 14L * 24 * 60 * 60 * 1000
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
