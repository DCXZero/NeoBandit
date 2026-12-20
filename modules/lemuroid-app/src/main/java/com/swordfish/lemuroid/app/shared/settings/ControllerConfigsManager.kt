package com.swordfish.lemuroid.app.shared.settings

import android.content.SharedPreferences
import com.swordfish.lemuroid.lib.controller.ControllerConfig
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.SystemCoreConfig
import com.swordfish.lemuroid.lib.library.SystemID
import com.swordfish.lemuroid.lib.nativelib.NativeInput
import dagger.Lazy
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext

class ControllerConfigsManager(
    private val sharedPreferences: Lazy<SharedPreferences>,
) {
    /**
     * Lemuroid-S: what the "Automatic" controller type picks for the game (see
     * AutomaticControllerDetector): [sixButtons] for 3/4 or 6 buttons, [vertical] for WonderSwan's
     * landscape or portrait; null when unknown (the first controller).
     */
    suspend fun getControllerConfigs(
        systemId: SystemID,
        systemCoreConfig: SystemCoreConfig,
        sixButtons: Boolean? = null,
        vertical: Boolean? = null,
    ): Map<Int, ControllerConfig> =
        withContext(Dispatchers.IO) {
            systemCoreConfig.controllerConfigs.entries
                .associate { (port, controllers) ->
                    val currentName =
                        sharedPreferences.get().getString(
                            getSharedPreferencesId(systemId.dbname, systemCoreConfig.coreID, port),
                            null,
                        )

                    val index =
                        NativeInput.chooseController(
                            port,
                            controllers.map { it.name },
                            currentName,
                            sixButtons,
                            vertical,
                        )
                    val currentController = controllers.getOrElse(index) { controllers.first() }

                    port to currentController
                }
        }

    /** Lemuroid-S: whether the system/core is told it uses the "Automatic" controller type. */
    suspend fun usesAutomatic(
        systemId: SystemID,
        systemCoreConfig: SystemCoreConfig,
    ): Boolean =
        withContext(Dispatchers.IO) {
            val controllers = systemCoreConfig.controllerConfigs[0] ?: return@withContext false
            val name =
                sharedPreferences.get().getString(
                    getSharedPreferencesId(systemId.dbname, systemCoreConfig.coreID, 0),
                    null,
                )
            NativeInput.usesAutomatic(controllers.map { it.name }, name)
        }

    companion object {
        /** Lemuroid-S: the controller type picking 4/3 or 6 buttons per game (see AutomaticControllerDetector). */
        const val AUTOMATIC = NativeInput.AUTOMATIC

        /**
         * Genesis, Mega-CD, 32X and arcade (a 6-button choice) and WonderSwan (a portrait choice):
         * the first controller.
         */
        fun supportsAutomatic(
            port: Int,
            controllers: List<ControllerConfig>,
        ): Boolean = NativeInput.supportsAutomatic(port, controllers.map { it.name })

        fun getSharedPreferencesId(
            systemId: String,
            coreID: CoreID,
            port: Int,
        ) = NativeInput.controllerPreferenceKey(systemId, coreID.coreName, port)
    }
}
