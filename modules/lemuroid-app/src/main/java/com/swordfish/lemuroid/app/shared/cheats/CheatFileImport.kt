package com.swordfish.lemuroid.app.shared.cheats

import com.swordfish.lemuroid.lib.nativelib.NativeCheats

/**
 * Lemuroid-S: reads cheat files picked by the user ("Import" on the Cheats page), in the formats
 *  - RetroArch / libretro (.cht): see [ChtFile]
 *  - mGBA (.cheats / .cheat): each cheat is a "# Name" line followed by its code lines; lines starting
 *    with "!" ("!disabled", "!PARv3"...) are mGBA's own options, written before the cheat they belong
 *    to, and are skipped (the core detects the code type itself).
 *  - GameHacking.org XML exports
 * Plain code lines with no name at all are read as one cheat. Parsed in shared C++; cheats whose codes
 * aren't valid (any text that isn't hex codes, Game Genie or CWCheat) are left out.
 */
object CheatFileImport {
    /** Bigger files aren't cheat files (RetroArch's biggest are a few hundred KB). */
    const val MAX_FILE_BYTES = 4 * 1024 * 1024

    class Result(
        val cheats: List<Cheat>,
        /** Cheats left out because their codes aren't valid. */
        val skipped: Int,
    )

    /** Only cheats whose codes look like real codes are kept (checked in shared C++). */
    fun parse(text: String): Result {
        val result = NativeCheats.import(text)
        return Result(result.cheats.map { Cheat.fromEntry(it) }, result.skipped)
    }
}
