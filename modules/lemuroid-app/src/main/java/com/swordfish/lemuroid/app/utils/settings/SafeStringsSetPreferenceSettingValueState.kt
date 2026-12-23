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
fun rememberSafePreferenceStringsSetSettingState(
    key: String,
    defaultValue: Set<String>,
    preferences: SharedPreferences = PreferenceManager.getDefaultSharedPreferences(LocalContext.current),
): SafeStringsSetPreferenceSettingValueState =
    remember(preferences, key, defaultValue) {
        SafeStringsSetPreferenceSettingValueState(preferences, key, defaultValue)
    }.also { FollowPreference(preferences, key, it::reload) }

class SafeStringsSetPreferenceSettingValueState(
    private val preferences: SharedPreferences,
    val key: String,
    private val defaultValue: Set<String>,
) : SettingValueState<Set<String>> {
    private var _value by mutableStateOf(preferences.safeGetStringSet(key, defaultValue)!!)

    override var value: Set<String>
        set(index) {
            _value = index
            preferences.edit { putStringSet(key, _value) }
        }
        get() = _value.toSet()

    /** NeoBandit: reads the preference again (it was changed elsewhere, e.g. another screen). */
    fun reload() {
        _value = preferences.safeGetStringSet(key, defaultValue)!!
    }

    override fun reset() {
        value = defaultValue
    }
}
