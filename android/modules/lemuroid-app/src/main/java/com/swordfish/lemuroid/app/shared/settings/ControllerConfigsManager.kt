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
     * NeoBandit: what the "Automatic" controller type picks for the game (see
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
                            controllers.map { it.name },
                            currentName,
                            sixButtons,
                            vertical,
                        )
                    val currentController = controllers.getOrElse(index) { controllers.first() }

                    port to currentController
                }
        }

    /** NeoBandit: whether any of the system's players uses the "Automatic" controller type. */
    suspend fun usesAutomatic(
        systemId: SystemID,
        systemCoreConfig: SystemCoreConfig,
    ): Boolean =
        withContext(Dispatchers.IO) {
            systemCoreConfig.controllerConfigs.any { (port, controllers) ->
                val name =
                    sharedPreferences.get().getString(
                        getSharedPreferencesId(systemId.dbname, systemCoreConfig.coreID, port),
                        null,
                    )
                NativeInput.usesAutomatic(controllers.map { it.name }, name)
            }
        }

    companion object {
        /** NeoBandit: the controller type picking 4/3 or 6 buttons per game (see AutomaticControllerDetector). */
        const val AUTOMATIC = NativeInput.AUTOMATIC

        /** Genesis, Mega-CD, 32X and arcade (a 6-button choice) and WonderSwan (a portrait choice). */
        fun supportsAutomatic(controllers: List<ControllerConfig>): Boolean =
            NativeInput.supportsAutomatic(controllers.map { it.name })

        fun getSharedPreferencesId(
            systemId: String,
            coreID: CoreID,
            port: Int,
        ) = NativeInput.controllerPreferenceKey(systemId, coreID.coreName, port)
    }
}
