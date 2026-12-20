package com.swordfish.lemuroid.app.shared.cheats

import com.swordfish.lemuroid.lib.nativelib.NativeCheats

/**
 * Lemuroid-S: reads and writes RetroArch's cheat files (.cht):
 *
 *   cheats = 2
 *   cheat0_desc = "Infinite lives"
 *   cheat0_code = "00A1B2C3+00000063"
 *   cheat0_enable = false
 *
 * Cheats are always written turned off: Lemuroid-S starts every game with all cheats off. Cheats the
 * user added are marked with "cheatN_lemuroids_custom = true" and pinned ones with
 * "cheatN_lemuroids_pinned = true", which RetroArch ignores. RetroArch's memory-search cheats (an
 * address instead of a code) aren't supported and are skipped. The format is handled in shared C++
 * (native/shared/src/cheats).
 */
object ChtFile {
    fun parse(text: String): List<Cheat> = NativeCheats.parseCht(text).map { Cheat.fromEntry(it) }

    fun write(cheats: List<Cheat>): String = NativeCheats.writeCht(cheats.map { it.toEntry() })
}
