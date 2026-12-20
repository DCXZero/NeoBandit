package com.swordfish.lemuroid.app.shared.cheats

import com.swordfish.lemuroid.lib.nativelib.NativeCheats

/**
 * Lemuroid-S: reads cheat files picked by the user ("Import" on the Cheats page), in the formats
 *  - RetroArch / libretro (.cht): see [ChtFile]
 *  - mGBA (.cheats / .cheat): each cheat is a "# Name" line followed by its code lines; lines starting
 *    with "!" ("!disabled", "!PARv3"...) are mGBA's own options, written before the cheat they belong
 *    to, and are skipped (the core detects the code type itself).
 * Plain code lines with no name at all are read as one cheat. Parsed in shared C++.
 */
object CheatFileImport {
    fun parse(text: String): List<Cheat> = NativeCheats.parseImport(text).map { Cheat.fromEntry(it) }
}
