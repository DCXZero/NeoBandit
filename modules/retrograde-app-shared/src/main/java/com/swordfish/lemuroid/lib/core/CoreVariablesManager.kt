package com.swordfish.lemuroid.lib.core

import android.content.SharedPreferences
import com.swordfish.lemuroid.lib.library.SystemCoreConfig
import com.swordfish.lemuroid.lib.nativelib.NativeCoreOptions
import dagger.Lazy
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext

/**
 * The core options a game starts with. Lemuroid-S: the rules (defaults, the user's choices, linked
 * settings, per-game keys) are in shared C++ (NativeCoreOptions); the choices are read here.
 */
class CoreVariablesManager(
    private val sharedPreferences: Lazy<SharedPreferences>,
) {
    suspend fun getOptionsForCore(
        systemCoreConfig: SystemCoreConfig,
        gameFileName: String? = null,
    ): List<CoreVariable> =
        withContext(Dispatchers.IO) {
            val prefix = computeSharedPreferenceKey("", systemCoreConfig.coreID.coreName)
            val stored =
                sharedPreferences
                    .get()
                    .all
                    .filterKeys { it.startsWith(prefix) }
                    .mapNotNull { (key, value) ->
                        when (value) {
                            is Boolean -> NativeCoreOptions.Stored(key, if (value) "enabled" else "disabled", false)
                            is String -> NativeCoreOptions.Stored(key, value, true)
                            else -> null
                        }
                    }
            NativeCoreOptions
                .optionsForCore(systemCoreConfig.systemID, systemCoreConfig.coreID.name, stored, gameFileName)
                .map { (key, value) -> CoreVariable(key, value) }
        }

    companion object {
        /** Lemuroid-S: core settings are kept per core (shared by its consoles), not per console. */
        fun computeSharedPreferenceKey(
            retroVariableName: String,
            coreName: String,
        ): String = NativeCoreOptions.preferenceKey(retroVariableName, coreName)
    }
}
