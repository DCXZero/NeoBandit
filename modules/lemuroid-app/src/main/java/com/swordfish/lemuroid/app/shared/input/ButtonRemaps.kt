package com.swordfish.lemuroid.app.shared.input

import android.content.Context
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.nativelib.NativeInput
import com.swordfish.lemuroid.lib.storage.MainFolder
import timber.log.Timber

/**
 * Lemuroid-S: per-game button remaps, read from RetroArch's remap files (.rmp), named like
 * RetroArch's: <core name>/<game file name without extension>.rmp, e.g. "FinalBurn Neo/mslug3.rmp".
 *  1. Lemuroid-S/remaps/<core>/<game>.rmp: the user's own (e.g. copied from RetroArch's
 *     config/remaps folder)
 *  2. the app's own (assets/remaps), e.g. the Metal Slug games' layout
 *
 * Only RetroPad buttons are read ("input_playerN_btn_X = id"): the button X of player N sends the
 * RetroPad button id instead (-1: nothing). There's no screen for editing them.
 */
object ButtonRemaps {
    fun load(
        context: Context,
        game: Game,
        coreID: CoreID,
    ): Map<Int, Map<Int, Int?>> {
        val gameName = game.fileName.substringBeforeLast('.')
        val text =
            coreFolderNames(coreID).firstNotNullOfOrNull { core ->
                readUserFile(context, core, gameName) ?: readAppFile(context, core, gameName)
            } ?: return emptyMap()
        return parse(text).also { if (it.isNotEmpty()) Timber.i("Button remaps for ${game.fileName}: $it") }
    }

    /** Per port: key code to the key code it sends instead (null: nothing). */
    fun parse(text: String): Map<Int, Map<Int, Int?>> =
        NativeInput.parseRemaps(text).mapValues { (_, buttons) ->
            buttons.entries.associate { (source, target) ->
                RetroPadKeys.keyCode(source)!! to
                    if (target == NativeInput.NO_BUTTON) null else RetroPadKeys.keyCode(target)
            }
        }

    private fun readUserFile(
        context: Context,
        core: String,
        gameName: String,
    ): String? =
        runCatching {
            MainFolder(
                context,
            ).folder(REMAPS_FOLDER, core, create = false)?.read("$gameName.rmp")?.toString(Charsets.UTF_8)
        }.getOrNull()

    private fun readAppFile(
        context: Context,
        core: String,
        gameName: String,
    ): String? =
        runCatching {
            context.assets
                .open("$REMAPS_FOLDER/$core/$gameName.rmp")
                .bufferedReader()
                .use { it.readText() }
        }.getOrNull()

    /** RetroArch names remap folders after the core's library name; the display name as a fallback. */
    private fun coreFolderNames(coreID: CoreID): List<String> = NativeInput.remapFolders(coreID.name)

    private const val REMAPS_FOLDER = "remaps"
}
