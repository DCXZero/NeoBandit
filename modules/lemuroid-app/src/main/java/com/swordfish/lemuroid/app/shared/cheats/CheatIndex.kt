package com.swordfish.lemuroid.app.shared.cheats

import android.content.Context
import com.swordfish.lemuroid.lib.nativelib.NativeCheats

/**
 * Lemuroid-S: the names of libretro's cheat files (libretro-database, cht/<system>/<name>.cht), shipped
 * with the app (assets/cheats-index.txt, made by scripts/cheats/make-index.py), so a game's cheats can
 * be found without listing the server. Cheat files are named after the games, like covers, but not
 * always exactly ("(USA)" vs "(USA, Europe)", "(Action Replay)"...): when there's no exact match, files
 * of the same game in the same region are used, merged. The matching is in shared C++
 * (native/shared/src/cheats).
 */
object CheatIndex {
    /** The cheat files to use for a game called [gameName] on [systemFolder] (libretro's name). */
    fun match(
        context: Context,
        systemFolder: String,
        gameName: String,
    ): List<String> {
        NativeCheats.ensureIndex {
            runCatching {
                context.applicationContext.assets
                    .open(ASSET)
                    .bufferedReader()
                    .use { it.readText() }
            }.getOrDefault("")
        }
        return NativeCheats.matchIndex(systemFolder, gameName)
    }

    private const val ASSET = "cheats-index.txt"
}
