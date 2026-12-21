package com.swordfish.lemuroid.lib.saves

import com.swordfish.lemuroid.lib.core.CoreVariable
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.nativelib.NativeSaves
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import timber.log.Timber
import java.io.File

/**
 * Lemuroid-S: a core's compiled-shader cache (Azahar's saves/Azahar/shaders) is deleted when its
 * option is turned off, to free the space: right away from the settings, and when a game starts
 * with it off (a change made in the game menu, or a cache left by a running game).
 */
object ShaderCaches {
    /** The core option that turns [coreID]'s shader cache on, if the core keeps one. */
    fun option(coreID: CoreID): String? = NativeSaves.shaderCache(coreID.name)?.first

    /** Deletes [coreID]'s shader cache. */
    fun delete(
        directoriesManager: DirectoriesManager,
        coreID: CoreID,
    ) {
        val folder = NativeSaves.shaderCache(coreID.name)?.second ?: return
        val dir = File(directoriesManager.getSavesDirectory(), folder)
        if (dir.exists() && !dir.deleteRecursively()) Timber.w("Could not delete the shader cache $dir")
    }

    /** Deletes [coreID]'s shader cache when [variables] (the core's options for a game) turn it off. */
    fun deleteIfOff(
        directoriesManager: DirectoriesManager,
        coreID: CoreID,
        variables: Array<CoreVariable>,
    ) {
        val option = option(coreID) ?: return
        if (variables.any { it.key == option && it.value == "disabled" }) delete(directoriesManager, coreID)
    }
}
