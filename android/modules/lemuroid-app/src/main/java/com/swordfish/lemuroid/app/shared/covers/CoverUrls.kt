package com.swordfish.lemuroid.app.shared.covers

import android.content.Context
import android.net.Uri
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.SystemID
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.nativelib.NativeCovers
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.lemuroid.lib.storage.MainFolder
import timber.log.Timber

/**
 * Builds the list of URLs to try for a game's artwork, following RetroArch's thumbnail method:
 *  - the image is named after the game's database name, with the characters &*\/:`<>?\|" replaced by _
 *  - if there's none, the closest one libretro has: another region, revision, set of languages... (covers.txt
 *    in the assets lists them all), or a picture of the game when it has no box art
 *  - a game that isn't in that list is tried without [..] tags and then without (..) tags too, like
 *    RetroArch's "Thumbnail Matching" options
 *  - each name is tried on the libretro thumbnails server first, then on libretro's GitHub copy
 */
object CoverUrls {
    private const val LIBRETRO_SERVER = "https://thumbnails.libretro.com"
    private const val GITHUB_SERVER = "https://raw.githubusercontent.com/libretro-thumbnails"

    private val FORBIDDEN_CHARACTERS = Regex("[&*/:`<>?\\\\|\"]")
    private val SQUARE_BRACKET_TAGS = Regex("\\s*\\[[^]]*]")
    private val ROUND_BRACKET_TAGS = Regex("\\s*\\([^)]*\\)")

    @Volatile
    private var coverList: NativeCovers? = null

    /** Which artwork to look for: console folder, artwork type and file names, like RetroArch. */
    fun target(
        context: Context,
        game: Game,
    ): CoverTarget? {
        val system = runCatching { GameSystem.findById(game.systemId) }.getOrNull() ?: return null
        val names = nameVariants(game.title)
        if (names.isEmpty()) return null
        val mainFolderSystem = MainFolder.SYSTEM_FOLDERS[system.id] ?: system.id.dbname
        // "https://.../Named_Boxarts/<name>.png"
        val databaseName =
            game.coverFrontUrl
                ?.substringAfter("/${ArtworkType.BOX_ART.libretroFolder}/", "")
                ?.removeSuffix(".png")
                ?.takeIf { it.isNotEmpty() && it != names.first() }
        return CoverTarget(
            systemFolder = thumbnailSystemName(system),
            mainFolderSystem = mainFolderSystem,
            artworkType = artworkType(context, system),
            names = names,
            systemDbName = system.id.dbname,
            databaseName = databaseName,
        )
    }

    /** Ordered list of artwork URLs to try for [game]. Empty when nothing can be computed. */
    fun candidates(
        context: Context,
        game: Game,
    ): List<String> = target(context, game)?.let { candidates(context, it) } ?: emptyList()

    /** Reads the list of covers the first time: not for the main thread. */
    fun candidates(
        context: Context,
        target: CoverTarget,
    ): List<String> {
        val folder = target.artworkType.libretroFolder

        fun urls(
            system: String,
            folder: String,
            name: String,
        ) = listOf(libretroServerUrl(system, folder, name), githubUrl(system, folder, name))

        val exactNames = listOfNotNull(target.databaseName, target.exactName)
        val exact = exactNames.flatMap { urls(target.systemFolder, folder, it) }
        val closest = coverList(context)?.find(target.systemDbName, exactNames)
        val others =
            if (closest != null) {
                // The other kinds of artwork have the same names.
                val closestFolder = if (target.artworkType == ArtworkType.BOX_ART) closest.folder else folder
                urls(closest.system, closestFolder, closest.name)
            } else {
                target.names.flatMap { urls(target.systemFolder, folder, it) }
            }
        return (exact + others).distinct()
    }

    @Synchronized
    private fun coverList(context: Context): NativeCovers? =
        coverList ?: runCatching { NativeCovers(context.assets.open("covers.txt").use { it.readBytes() }) }
            .onFailure { Timber.e(it, "The list of covers couldn't be read") }
            .getOrNull()
            ?.also { coverList = it }

    /** The artwork type for [system]: its own setting if set, otherwise the global one. */
    fun artworkType(
        context: Context,
        system: GameSystem,
    ): ArtworkType {
        val preferences = SharedPreferencesHelper.getSharedPreferences(context)
        val systemValue = preferences.getString(systemArtworkKey(context, system), defaultSystemArtwork(system))
        val globalValue = preferences.getString(context.getString(R.string.pref_key_artwork_type), null)
        return ArtworkType.fromPrefValue(systemValue)
            ?: ArtworkType.fromPrefValue(globalValue)
            ?: ArtworkType.DEFAULT
    }

    /** NeoBandit: arcade games' are often flyers: a picture of the game says more. The others have the general one. */
    fun defaultSystemArtwork(system: GameSystem): String =
        when (system.id) {
            SystemID.FBNEO, SystemID.MAME2003PLUS -> ArtworkType.SCREENSHOT.prefValue
            else -> ArtworkType.PREF_VALUE_DEFAULT
        }

    fun systemArtworkKey(
        context: Context,
        system: GameSystem,
    ): String = context.getString(R.string.pref_key_artwork_type_system_prefix) + system.id.dbname

    private fun thumbnailSystemName(system: GameSystem): String {
        // The specific MAME version Lemuroid uses has no folder of its own on the server.
        return if (system.id == SystemID.MAME2003PLUS) "MAME" else system.libretroFullName
    }

    private fun nameVariants(gameName: String): List<String> {
        val exact = gameName.trim()
        val withoutSquareTags = exact.replace(SQUARE_BRACKET_TAGS, "").trim()
        val withoutAnyTags = withoutSquareTags.replace(ROUND_BRACKET_TAGS, "").trim()
        return listOf(exact, withoutSquareTags, withoutAnyTags)
            .filter { it.isNotBlank() }
            .distinct()
            .map { it.replace(FORBIDDEN_CHARACTERS, "_") }
    }

    private fun libretroServerUrl(
        systemName: String,
        folder: String,
        name: String,
    ): String = "$LIBRETRO_SERVER/${Uri.encode(systemName)}/$folder/${Uri.encode(name)}.png"

    private fun githubUrl(
        systemName: String,
        folder: String,
        name: String,
    ): String {
        // GitHub repositories use underscores instead of spaces, e.g. "Nintendo_-_Game_Boy".
        val repository = systemName.replace(" ", "_")
        return "$GITHUB_SERVER/${Uri.encode(repository)}/master/$folder/${Uri.encode(name)}.png"
    }
}
