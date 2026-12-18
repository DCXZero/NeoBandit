package com.swordfish.lemuroid.app.mobile.feature.settings

import android.content.Context
import android.content.SharedPreferences
import androidx.core.content.edit
import com.fredporciuncula.flow.preferences.FlowSharedPreferences
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.shared.settings.HDModeQuality
import com.swordfish.lemuroid.common.math.Fraction
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import dagger.Lazy
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.withContext

class SettingsManager(
    private val context: Context,
    sharedPreferences: Lazy<SharedPreferences>,
) {
    private val sharedPreferences by lazy { FlowSharedPreferences(sharedPreferences.get()) }

    private fun getString(resId: Int) = context.getString(resId)

    suspend fun autoSave() = booleanPreference(R.string.pref_key_autosave, true)

    suspend fun hapticFeedbackMode() = stringPreference(R.string.pref_key_haptic_feedback_mode, "press")

    suspend fun lowLatencyAudio() = booleanPreference(R.string.pref_key_low_latency_audio, false)

    /**
     * Lemuroid-S: HD mode is one of the display filters ("hd"), instead of a switch that hid the
     * filters; its quality slider is used while it's the chosen filter.
     */
    suspend fun screenFilter() = migrated(stringPreference(R.string.pref_key_shader_filter, DEFAULT_SHADER_FILTER))

    suspend fun hdMode() = screenFilter() == HD_FILTER

    /** Lemuroid-S: the video filter for [systemDbName]: its own choice, or the general one. */
    suspend fun screenFilter(systemDbName: String): String {
        val own =
            withContext(Dispatchers.IO) {
                sharedPreferences
                    .getString(screenFilterSystemKey(context, systemDbName), SYSTEM_DEFAULT)
                    .asFlow()
                    .first()
            }
        return if (own == SYSTEM_DEFAULT) screenFilter() else migrated(own)
    }

    private fun migrated(filter: String) = migratedFilter(filter)

    suspend fun hdMode(systemDbName: String) = screenFilter(systemDbName) == HD_FILTER

    suspend fun viewportAlignment() = stringPreference(R.string.pref_key_viewport_alignment, "center")

    suspend fun hdModeQuality() =
        HDModeQuality.parse(intPreference(R.string.pref_key_hd_mode_quality, DEFAULT_HD_MODE_QUALITY))

    suspend fun tiltSensitivity() = floatPreference(R.string.pref_key_tilt_sensitivity_index, 10, 6)

    suspend fun autoSaveSync() = booleanPreference(R.string.pref_key_save_sync_auto, false)

    suspend fun syncSaves() = booleanPreference(R.string.pref_key_save_sync_enable, true)

    suspend fun syncStatesCores() = stringSetPreference(R.string.pref_key_save_sync_cores, setOf())

    suspend fun enableRumble() = booleanPreference(R.string.pref_key_enable_rumble, false)

    suspend fun enableImmersiveMode() = booleanPreference(R.string.pref_key_enable_immersive_mode, false)

    suspend fun fastForwardSpeed(): Int =
        stringPreference(R.string.pref_key_fast_forward_speed, DEFAULT_FAST_FORWARD_SPEED)
            .toIntOrNull() ?: DEFAULT_FAST_FORWARD_SPEED.toInt()

    suspend fun fastForwardAudioMode() =
        stringPreference(R.string.pref_key_fast_forward_audio, DEFAULT_FAST_FORWARD_AUDIO)

    /** Volume used while fast-forwarding in "lower" mode, from 0.0 to 1.0 (stored in steps of 10%). */
    suspend fun fastForwardVolume() =
        floatPreference(R.string.pref_key_fast_forward_volume, 10, DEFAULT_FAST_FORWARD_VOLUME_STEPS)

    /** Lemuroid-S: game volume, from 0.0 to 1.0 (stored in steps of 10%). */
    suspend fun gameVolume() = floatPreference(R.string.pref_key_game_volume, 10, DEFAULT_GAME_VOLUME_STEPS)

    suspend fun showFastForwardButton() = booleanPreference(R.string.pref_key_fast_forward_button, true)

    suspend fun showTurboButton() = booleanPreference(R.string.pref_key_turbo_button, true)

    /** The fast-forward button setting for [systemDbName]: its own choice, or the global setting. */
    suspend fun showFastForwardButton(systemDbName: String): Boolean {
        val choice =
            withContext(Dispatchers.IO) {
                sharedPreferences
                    .getString(
                        fastForwardButtonSystemKey(context, systemDbName),
                        FAST_FORWARD_BUTTON_DEFAULT,
                    ).asFlow()
                    .first()
            }
        return when (choice) {
            FAST_FORWARD_BUTTON_SHOW -> true
            FAST_FORWARD_BUTTON_HIDE -> false
            else -> showFastForwardButton()
        }
    }

    /** Lemuroid-S: the turbo button setting for [systemDbName]: its own choice, or the global setting. */
    suspend fun showTurboButton(systemDbName: String): Boolean =
        withContext(Dispatchers.IO) { turboButtonShown(context, systemDbName) }

    /** Lemuroid-S: whether the turbo button is hidden by [systemDbName]'s own choice (not the global one). */
    suspend fun turboButtonHiddenForSystem(systemDbName: String): Boolean =
        withContext(Dispatchers.IO) {
            SharedPreferencesHelper
                .getSharedPreferences(context)
                .getString(turboButtonSystemKey(context, systemDbName), FAST_FORWARD_BUTTON_DEFAULT) ==
                FAST_FORWARD_BUTTON_HIDE
        }

    /** Minutes between timed auto-saves while playing. 0 means off. */
    suspend fun periodicAutoSaveMinutes(): Int =
        stringPreference(R.string.pref_key_periodic_autosave_minutes, "30").toIntOrNull() ?: 0

    suspend fun showFramerate() = booleanPreference(R.string.pref_key_show_framerate, false)

    /** Lemuroid-S: the FPS overlay: [FRAMERATE_OFF], [FRAMERATE_FPS] or [FRAMERATE_DETAILED]. */
    suspend fun framerateMode(): Int =
        when {
            !showFramerate() -> FRAMERATE_OFF
            booleanPreference(R.string.pref_key_show_framerate_detailed, false) -> FRAMERATE_DETAILED
            else -> FRAMERATE_FPS
        }

    /** Lemuroid-S: the FPS overlay in the top right corner instead of the top left. */
    suspend fun framerateRight() = booleanPreference(R.string.pref_key_framerate_right, false)

    /** Lemuroid-S: 30 fps mode, to save battery. */
    suspend fun halfFrameRate() = booleanPreference(R.string.pref_key_half_frame_rate, false)

    private suspend fun booleanPreference(
        keyId: Int,
        default: Boolean,
    ): Boolean =
        withContext(Dispatchers.IO) {
            sharedPreferences
                .getBoolean(getString(keyId), default)
                .asFlow()
                .first()
        }

    private suspend fun stringPreference(
        keyId: Int,
        default: String,
    ): String =
        withContext(Dispatchers.IO) {
            sharedPreferences
                .getString(getString(keyId), default)
                .asFlow()
                .first()
        }

    private suspend fun stringSetPreference(
        keyId: Int,
        default: Set<String>,
    ): Set<String> =
        withContext(Dispatchers.IO) {
            sharedPreferences
                .getStringSet(getString(keyId), default)
                .asFlow()
                .first()
        }

    private suspend fun floatPreference(
        keyId: Int,
        denominator: Int,
        defaultNumerator: Int,
    ): Float =
        withContext(Dispatchers.IO) {
            sharedPreferences
                .getInt(getString(keyId), defaultNumerator)
                .asFlow()
                .map { Fraction(it, denominator).floatValue }
                .first()
        }

    private suspend fun intPreference(
        keyId: Int,
        default: Int,
    ): Int =
        withContext(Dispatchers.IO) {
            sharedPreferences
                .getInt(getString(keyId), default)
                .asFlow()
                .first()
        }

    companion object {
        const val DEFAULT_FAST_FORWARD_SPEED = "4"
        const val DEFAULT_FAST_FORWARD_VOLUME_STEPS = 2
        const val DEFAULT_FAST_FORWARD_AUDIO = "lower"
        const val HD_FILTER = "hd"
        private const val REMOVED_XBR_FILTER = "xbr"

        /** Lemuroid-S: Sharp: faithful, the lightest, and right at any resolution. */
        const val DEFAULT_SHADER_FILTER = "sharp"
        const val DEFAULT_HD_MODE_QUALITY = 0

        const val DEFAULT_GAME_VOLUME_STEPS = 10

        const val FAST_FORWARD_BUTTON_DEFAULT = "default"
        const val FAST_FORWARD_BUTTON_SHOW = "show"
        const val FAST_FORWARD_BUTTON_HIDE = "hide"

        /** Stored for a system that follows the general setting (per-system filter...). */
        const val SYSTEM_DEFAULT = "default"

        /** Lemuroid-S: a removed filter read before its stored value is migrated (xBR is now HD). */
        fun migratedFilter(filter: String) = if (filter == REMOVED_XBR_FILTER) HD_FILTER else filter

        /** Lemuroid-S: xBR was removed; HD mode looks the same at a much lower cost. */
        fun migrateRemovedFilters(context: Context) {
            val prefs = SharedPreferencesHelper.getSharedPreferences(context)
            val generalKey = context.getString(R.string.pref_key_shader_filter)
            val systemPrefix = context.getString(R.string.pref_key_shader_filter_system_prefix)
            val keys =
                prefs.all
                    .filter { (key, value) ->
                        (key == generalKey || key.startsWith(systemPrefix)) &&
                            value == REMOVED_XBR_FILTER
                    }.keys
            if (keys.isEmpty()) return
            prefs.edit { keys.forEach { putString(it, HD_FILTER) } }
        }

        fun screenFilterSystemKey(
            context: Context,
            systemDbName: String,
        ) = context.getString(R.string.pref_key_shader_filter_system_prefix) + systemDbName

        fun fastForwardButtonSystemKey(
            context: Context,
            systemDbName: String,
        ) = context.getString(R.string.pref_key_fast_forward_button_system_prefix) + systemDbName

        fun turboButtonSystemKey(
            context: Context,
            systemDbName: String,
        ) = context.getString(R.string.pref_key_turbo_button_system_prefix) + systemDbName

        const val FRAMERATE_OFF = 0
        const val FRAMERATE_FPS = 1
        const val FRAMERATE_DETAILED = 2

        /** Lemuroid-S: the FPS overlay choice (Off, FPS, Detailed), kept as the old switch plus "detailed". */
        fun framerateMode(context: Context): Int {
            val preferences = SharedPreferencesHelper.getSharedPreferences(context)
            return when {
                !preferences.getBoolean(context.getString(R.string.pref_key_show_framerate), false) -> {
                    FRAMERATE_OFF
                }

                preferences.getBoolean(context.getString(R.string.pref_key_show_framerate_detailed), false) -> {
                    FRAMERATE_DETAILED
                }

                else -> {
                    FRAMERATE_FPS
                }
            }
        }

        fun setFramerateMode(
            context: Context,
            mode: Int,
        ) {
            SharedPreferencesHelper
                .getSharedPreferences(context)
                .edit()
                .putBoolean(context.getString(R.string.pref_key_show_framerate), mode != FRAMERATE_OFF)
                .putBoolean(context.getString(R.string.pref_key_show_framerate_detailed), mode == FRAMERATE_DETAILED)
                .apply()
        }

        fun framerateRight(context: Context): Boolean =
            SharedPreferencesHelper
                .getSharedPreferences(context)
                .getBoolean(context.getString(R.string.pref_key_framerate_right), false)

        fun setFramerateRight(
            context: Context,
            right: Boolean,
        ) {
            SharedPreferencesHelper
                .getSharedPreferences(context)
                .edit()
                .putBoolean(context.getString(R.string.pref_key_framerate_right), right)
                .apply()
        }

        /** Whether the fast-forward button shows for [systemDbName] (its own choice, or the global one). */
        fun fastForwardButtonShown(
            context: Context,
            systemDbName: String,
        ): Boolean {
            val preferences = SharedPreferencesHelper.getSharedPreferences(context)
            return when (
                preferences.getString(
                    fastForwardButtonSystemKey(context, systemDbName),
                    FAST_FORWARD_BUTTON_DEFAULT,
                )
            ) {
                FAST_FORWARD_BUTTON_SHOW -> true
                FAST_FORWARD_BUTTON_HIDE -> false
                else -> preferences.getBoolean(context.getString(R.string.pref_key_fast_forward_button), true)
            }
        }

        /** Whether the turbo button shows for [systemDbName] (its own choice, or the global one). */
        fun turboButtonShown(
            context: Context,
            systemDbName: String,
        ): Boolean {
            val preferences = SharedPreferencesHelper.getSharedPreferences(context)
            return when (
                preferences.getString(
                    turboButtonSystemKey(context, systemDbName),
                    FAST_FORWARD_BUTTON_DEFAULT,
                )
            ) {
                FAST_FORWARD_BUTTON_SHOW -> true
                FAST_FORWARD_BUTTON_HIDE -> false
                else -> preferences.getBoolean(context.getString(R.string.pref_key_turbo_button), true)
            }
        }

        const val FAST_FORWARD_AUDIO_NORMAL = "normal"
        const val FAST_FORWARD_AUDIO_MUTE = "mute"
        const val FAST_FORWARD_AUDIO_LOWER = "lower"
    }
}
