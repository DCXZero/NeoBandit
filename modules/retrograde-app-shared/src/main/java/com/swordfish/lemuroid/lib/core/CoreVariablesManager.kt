package com.swordfish.lemuroid.lib.core

import android.content.SharedPreferences
import com.swordfish.lemuroid.lib.library.ExposedSetting
import com.swordfish.lemuroid.lib.library.SystemCoreConfig
import dagger.Lazy
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.security.InvalidParameterException

class CoreVariablesManager(
    private val sharedPreferences: Lazy<SharedPreferences>,
) {
    suspend fun getOptionsForCore(
        systemCoreConfig: SystemCoreConfig,
        gameFileName: String? = null,
    ): List<CoreVariable> {
        val defaultMap = convertCoreVariablesToMap(systemCoreConfig.defaultSettings)
        val coreVariables = retrieveCustomCoreVariables(systemCoreConfig)
        val chosenMap = defaultMap + convertCoreVariablesToMap(coreVariables)
        val linked =
            systemCoreConfig.linkedSettings
                .filter { (setting, _) -> chosenMap[setting.key] == setting.value }
                .flatMap { it.value }
        val coreVariablesMap = chosenMap + convertCoreVariablesToMap(linked)
        // Lemuroid-S: per-game option names (FBNeo's DIP switches) get the game's name; without a
        // game they can't be told to the core.
        return convertMapToCoreVariables(coreVariablesMap)
            .map { CoreVariable(ExposedSetting.resolveKey(it.key, gameFileName), it.value) }
            .filter { ExposedSetting.GAME !in it.key }
    }

    private fun convertMapToCoreVariables(variablesMap: Map<String, String>): List<CoreVariable> =
        variablesMap.entries.map {
            CoreVariable(it.key, it.value)
        }

    private fun convertCoreVariablesToMap(coreVariables: List<CoreVariable>): Map<String, String> =
        coreVariables.associate {
            it.key to it.value
        }

    private suspend fun retrieveCustomCoreVariables(systemCoreConfig: SystemCoreConfig): List<CoreVariable> =
        withContext(Dispatchers.IO) {
            val exposedKeys = systemCoreConfig.exposedSettings
            val exposedAdvancedKeys = systemCoreConfig.exposedAdvancedSettings

            val settings =
                (exposedKeys + exposedAdvancedKeys)
                    .associateBy { computeSharedPreferenceKey(it.key, systemCoreConfig.coreID.coreName) }

            sharedPreferences
                .get()
                .all
                .filter { it.key in settings }
                .mapNotNull { (key, value) ->
                    val result =
                        when (value!!) {
                            is Boolean -> if (value as Boolean) "enabled" else "disabled"
                            is String -> value as String
                            else -> throw InvalidParameterException("Invalid setting in SharedPreferences")
                        }
                    // Lemuroid-S: a value no longer offered (e.g. chosen in an older version, before a
                    // cap) is dropped, so the default applies, as the menus show.
                    val allowed = settings[key]?.let { allowedValues(it) }
                    if (value is String && allowed != null && result !in allowed) return@mapNotNull null
                    CoreVariable(computeOriginalKey(key, systemCoreConfig.coreID.coreName), result)
                }
        }

    /** The values [setting] offers, or null when it offers all the core's. */
    private fun allowedValues(setting: ExposedSetting): Set<String>? =
        setting.values
            .map { it.key }
            .takeIf { it.isNotEmpty() }
            ?.toSet() ?: setting.offeredValues?.toSet()

    companion object {
        private const val RETRO_OPTION_PREFIX = "cv"

        /** Lemuroid-S: core settings are kept per core (shared by its consoles), not per console. */
        fun computeSharedPreferenceKey(
            retroVariableName: String,
            coreName: String,
        ): String = "${computeSharedPreferencesPrefix(coreName)}$retroVariableName"

        fun computeOriginalKey(
            sharedPreferencesKey: String,
            coreName: String,
        ): String = sharedPreferencesKey.replace(computeSharedPreferencesPrefix(coreName), "")

        private fun computeSharedPreferencesPrefix(coreName: String): String = "${RETRO_OPTION_PREFIX}_${coreName}_"
    }
}
