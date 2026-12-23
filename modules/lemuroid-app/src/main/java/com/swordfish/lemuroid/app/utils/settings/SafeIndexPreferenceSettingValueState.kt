package com.swordfish.lemuroid.app.utils.settings

import android.content.SharedPreferences
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.platform.LocalContext
import androidx.core.content.edit
import androidx.preference.PreferenceManager
import com.alorma.compose.settings.storage.base.SettingValueState

@Composable
fun rememberSafePreferenceIndexSettingState(
    key: String,
    values: List<String>,
    defaultValue: String,
    preferences: SharedPreferences = PreferenceManager.getDefaultSharedPreferences(LocalContext.current),
): SafeIndexPreferenceSettingValueState =
    remember(preferences, key, values, defaultValue) {
        SafeIndexPreferenceSettingValueState(preferences, key, values, defaultValue)
    }.also { FollowPreference(preferences, key, it::reload) }

class SafeIndexPreferenceSettingValueState(
    private val preferences: SharedPreferences,
    val key: String,
    private val values: List<String>,
    private val defaultValue: String,
) : SettingValueState<Int> {
    private var _value by mutableStateOf(preferences.safeGetString(key, defaultValue))

    override var value: Int
        set(index) {
            _value = values[index]
            preferences.edit { putString(key, _value) }
        }
        get() = values.indexOf(_value)

    /** NeoBandit: reads the preference again (it was changed elsewhere, e.g. another screen). */
    fun reload() {
        _value = preferences.safeGetString(key, defaultValue)
    }

    override fun reset() {
        value = values.indexOf(defaultValue)
    }
}
