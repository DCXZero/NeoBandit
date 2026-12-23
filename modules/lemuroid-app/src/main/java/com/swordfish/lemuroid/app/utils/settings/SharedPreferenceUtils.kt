package com.swordfish.lemuroid.app.utils.settings

import android.content.SharedPreferences
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.rememberUpdatedState

fun SharedPreferences.safeGetInt(
    key: String,
    defValue: Int,
): Int {
    val result = runCatching { getInt(key, defValue) }
    return result.getOrDefault(defValue)
}

fun SharedPreferences.safeGetString(
    key: String,
    defValue: String?,
): String? {
    val result = runCatching { getString(key, defValue) }
    return result.getOrDefault(defValue)
}

fun SharedPreferences.safeGetBoolean(
    key: String,
    defValue: Boolean,
): Boolean {
    val result = runCatching { getBoolean(key, defValue) }
    return result.getOrDefault(defValue)
}

fun SharedPreferences.safeGetStringSet(
    key: String,
    defValue: Set<String>?,
): Set<String>? {
    val result = runCatching { getStringSet(key, defValue) }
    return result.getOrDefault(defValue)
}

/**
 * NeoBandit: calls [reload] when [key] changes in [preferences] (or they are cleared), so a setting
 * shown on a screen follows a change made on another one (e.g. the TV settings and "All settings").
 */
@Composable
internal fun FollowPreference(
    preferences: SharedPreferences,
    key: String,
    reload: () -> Unit,
) {
    val currentReload by rememberUpdatedState(reload)
    DisposableEffect(preferences, key) {
        // Kept here: preferences hold their listeners weakly.
        val listener =
            SharedPreferences.OnSharedPreferenceChangeListener { _, changed ->
                if (changed == null || changed == key) currentReload()
            }
        preferences.registerOnSharedPreferenceChangeListener(listener)
        onDispose { preferences.unregisterOnSharedPreferenceChangeListener(listener) }
    }
}
