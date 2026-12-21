package com.swordfish.lemuroid.app.shared.coreoptions

import android.content.Context
import com.swordfish.lemuroid.lib.library.ExposedSetting
import com.swordfish.lemuroid.lib.nativelib.NativeCoreOptions
import java.io.Serializable

data class LemuroidCoreOption(
    private val exposedSetting: ExposedSetting,
    private val coreOption: CoreOption,
) : Serializable {
    fun getKey(): String = exposedSetting.key

    /** Lemuroid-S: the same core values with this version's [setting] (its names, values, sections). */
    fun withSetting(setting: ExposedSetting): LemuroidCoreOption = copy(exposedSetting = setting)

    fun getDisplayName(context: Context): String = context.getString(exposedSetting.titleId)

    fun getEntries(context: Context): List<String> {
        val values = getEntriesValues()
        if (exposedSetting.values.isEmpty()) {
            return values.map { value ->
                value.replaceFirstChar { it.uppercaseChar() }
            }
        }
        val titles = exposedSetting.values.associate { it.key to it.titleId }
        return values.map { context.getString(titles.getValue(it)) }
    }

    fun getEntriesValues(): List<String> =
        NativeCoreOptions.entryValues(
            exposedSetting.values.map { it.key },
            exposedSetting.offeredValues,
            exposedSetting.appValues,
            coreOption.optionValues,
        )

    fun getCurrentValue(): String = coreOption.variable.value

    /** Lemuroid-S: shown with the choices (e.g. a warning), if any. */
    fun getDescription(context: Context): String? = exposedSetting.descriptionId?.let { context.getString(it) }

    /** Lemuroid-S: an internal resolution, whose first value is the native one. */
    fun raisesResolution(): Boolean = exposedSetting.raisesResolution

    /** Lemuroid-S: a change shows after the game is restarted. */
    fun needsRestart(): Boolean = exposedSetting.needsRestart

    /** Lemuroid-S: groups settings in the menus. */
    fun getSection(): Int = exposedSetting.section

    /** Lemuroid-S: a per-game option (named after the game by the core), see [ExposedSetting.GAME]. */
    fun isPerGame(): Boolean = exposedSetting.isPerGame

    /**
     * Lemuroid-S: the value a reset goes back to: the one Lemuroid-S sets ([lemuroidDefaults]),
     * otherwise the core's own default.
     */
    fun getDefaultValue(lemuroidDefaults: Map<String, String>): String =
        NativeCoreOptions.defaultValue(
            getEntriesValues(),
            lemuroidDefaults[getKey()],
            coreOption.coreDefault,
            getCurrentValue(),
        )

    fun getCurrentIndex(): Int = NativeCoreOptions.currentIndex(getEntriesValues(), getCurrentValue())
}
