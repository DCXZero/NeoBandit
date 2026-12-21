package com.swordfish.lemuroid.lib.library

import com.swordfish.lemuroid.lib.nativelib.NativeCoreOptions
import java.io.Serializable

/**
 * A core setting shown to the user.
 *
 * Lemuroid-S: [section] groups settings in the menus (a divider between sections). A [key] may
 * contain [GAME], replaced by the game's file name without extension, for options a core names
 * after the game (FBNeo's DIP switches): one setting then applies to every game that has it.
 */
data class ExposedSetting(
    val key: String,
    val titleId: Int,
    val values: ArrayList<Value> = arrayListOf(),
    val section: Int = 0,
    /** Lemuroid-S: shown with the choices (e.g. a warning). */
    val descriptionId: Int? = null,
    /**
     * Lemuroid-S: the values offered, instead of all the core's (e.g. 50% to 200% in steps of
     * 10%). The core must accept them, even those it doesn't list.
     */
    val offeredValues: ArrayList<String>? = null,
    /**
     * Lemuroid-S: an internal resolution: its first value is the native one. Raising it offers to
     * change video filters made for the native resolution.
     */
    val raisesResolution: Boolean = false,
    /**
     * Lemuroid-S: values the app turns into core values itself (the screens layout's "auto"):
     * offered although the core doesn't list them.
     */
    val appValues: Set<String> = emptySet(),
    /** Lemuroid-S: the core reads it only when a game starts: a change shows after a restart. */
    val needsRestart: Boolean = false,
) : Serializable {
    data class Value(
        val key: String,
        val titleId: Int,
    ) : Serializable

    val isPerGame: Boolean get() = GAME in key

    /** Whether the core option [coreKey] is this setting. */
    fun matches(coreKey: String): Boolean = NativeCoreOptions.matches(key, coreKey)

    companion object {
        const val GAME = "{game}"

        /** Lemuroid-S: the DS's and 3DS's screens layout value that follows the screen's orientation. */
        const val SCREENS_LAYOUT_AUTO = "auto"
    }
}
