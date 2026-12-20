package com.swordfish.lemuroid.app.shared.cheats

import com.swordfish.lemuroid.lib.nativelib.NativeCheats

/**
 * Lemuroid-S: one cheat, as in RetroArch's .cht files. A cheat with several code lines is still one
 * cheat: its lines are joined with "+" in [code], and the core applies them together.
 */
data class Cheat(
    val description: String,
    val code: String,
    /** Added or imported by the user, rather than from libretro's (RetroArch's) database. */
    val custom: Boolean = false,
    /** Shown at the top of its section. */
    val pinned: Boolean = false,
) {
    /**
     * Identifies the cheat while the game runs, even if the list around it changes. Made once: lists
     * of thousands of cheats look it up all the time.
     */
    val key: String = "$description\u0000$code"

    fun toEntry() = NativeCheats.Entry(description, code, custom, pinned)

    companion object {
        /** A code typed by the user, one line per code line, as stored in .cht files ("line+line"). */
        fun codeFromLines(text: String): String = NativeCheats.codeFromLines(text)

        /** [code]'s lines, for showing it. */
        fun codeLines(code: String): List<String> = NativeCheats.codeLines(code)

        /** Lemuroid-S: to and from the shared C++ cheats code (native/shared/src/cheats). */
        fun fromEntry(entry: NativeCheats.Entry) = Cheat(entry.description, entry.code, entry.custom, entry.pinned)

        const val CODE_SEPARATOR = "+"
    }
}
