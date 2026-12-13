package com.swordfish.lemuroid.app.shared.cheats

import android.content.Context
import com.swordfish.lemuroid.common.kotlin.writeBytesAtomic
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.libretrodroid.Variable
import okhttp3.OkHttpClient
import okhttp3.Request
import timber.log.Timber
import java.io.File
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
     * Downloads [game]'s cheat file into the core's folder if it isn't there yet. Games without one are
     * remembered for a while, so their loading isn't slowed down each time. Returns true when a file
     * was downloaded. Blocks: call it off the main thread.
     */
    fun downloadIfMissing(
        context: Context,
        game: Game,
    ): Boolean {
        val romset = romset(game) ?: return false
        val file = File(cheatsFolder(context), "$romset.ini")
        if (file.exists()) return false
        val missingMarker = File(File(context.cacheDir, MISSING_FOLDER), romset)
        if (System.currentTimeMillis() - missingMarker.lastModified() < MISSING_RETRY_MILLIS) return false
        return runCatching {
            val request = Request.Builder().url("$DATABASE_URL$romset.ini").build()
            httpClient.newCall(request).execute().use { response ->
                when {
                    response.isSuccessful -> {
                        val bytes = response.body?.bytes() ?: return@use false
                        file.parentFile?.mkdirs()
                        file.writeBytesAtomic(bytes)
                        true
                    }

                    response.code == HTTP_NOT_FOUND -> {
                        missingMarker.parentFile?.mkdirs()
                        missingMarker.writeText("")
                        missingMarker.setLastModified(System.currentTimeMillis())
                        false
                    }

                    else -> {
                        false
                    }
                }
            }
        }.onFailure { Timber.w(it, "Could not download FBNeo cheats of $romset") }
            .getOrDefault(false)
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
            .takeIf { it.isNotBlank() && it.all { c -> c.isLetterOrDigit() || c == '_' || c == '-' } }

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
