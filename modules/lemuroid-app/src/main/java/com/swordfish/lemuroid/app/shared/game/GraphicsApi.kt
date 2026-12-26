package com.swordfish.lemuroid.app.shared.game

import android.content.Context
import android.os.Build
import androidx.core.content.edit
import com.swordfish.lemuroid.BuildConfig
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.libretrodroid.LibretroDroid

/** NeoBandit: whether a game is drawn with OpenGL or Vulkan. */
object GraphicsApi {
    const val AUTOMATIC = "automatic"
    const val OPENGL = "opengl"
    const val VULKAN = "vulkan"
    val ALL = listOf(AUTOMATIC, OPENGL, VULKAN)

    /** The cores that draw with Vulkan themselves: what they gain is worth it. The rest only show a picture. */
    private val BETTER_WITH_VULKAN = setOf(CoreID.CITRA, CoreID.PPSSPP, CoreID.FLYCAST)

    /** Of each core: the times it was started without knowing yet if it works. And on what. */
    private const val PREFERENCES = "graphics_api"
    private const val SYSTEM = "system"
    private const val MAX_ATTEMPTS = 2

    /**
     * For a game that starts, not on the main thread: it starts the driver. "Automatic" is Vulkan on Android 10
     * and later with a good driver, for the cores that gain from it, unless it crashed twice in a row here.
     */
    fun usesVulkan(
        context: Context,
        setting: String,
        core: CoreID,
    ): Boolean {
        if (setting == VULKAN) return LibretroDroid.findVulkan(false) != null
        if (setting != AUTOMATIC || core !in BETTER_WITH_VULKAN) return false
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.Q) return false
        val preferences = preferences(context)
        // An update of the system may bring a new driver, and one of the app may fix it.
        val system = "${Build.FINGERPRINT} ${BuildConfig.VERSION_CODE}"
        val sameSystem = preferences.getString(SYSTEM, null) == system
        val attempts = if (sameSystem) preferences.getInt(core.name, 0) else 0
        if (attempts >= MAX_ATTEMPTS) return false
        // Written before the driver gets its chance to crash the app.
        preferences.edit(commit = true) {
            if (!sameSystem) clear()
            putString(SYSTEM, system)
            putInt(core.name, attempts + 1)
        }
        val good = LibretroDroid.findVulkan(true) != null
        if (!good) worked(context, core)
        return good
    }

    /** The game shows, or it was closed before with no error. */
    fun worked(
        context: Context,
        core: CoreID,
    ) {
        // At once: the process may be about to end.
        preferences(context).edit(commit = true) { remove(core.name) }
    }

    /** It closed the game with an error: "Automatic" doesn't try again. */
    fun failed(
        context: Context,
        core: CoreID,
    ) {
        preferences(context).edit(commit = true) { putInt(core.name, MAX_ATTEMPTS) }
    }

    fun reset(context: Context) {
        preferences(context).edit { clear() }
    }

    private fun preferences(context: Context) = context.getSharedPreferences(PREFERENCES, Context.MODE_PRIVATE)
}
