package com.swordfish.lemuroid.app.shared.coreoptions

import android.content.Context
import com.swordfish.lemuroid.lib.nativelib.NativeCoreOptions
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper

/**
 * Lemuroid-S: the name the emulated DS uses (melonDS DS asks the app for it). Empty: melonDS DS
 * uses its own ("melonDS DS"). Read when a game starts.
 */
object DSUsername {
    const val PREFERENCE_KEY = "ds_username"

    /** The DS firmware keeps up to 10 characters. */
    const val MAX_LENGTH = 10

    fun get(context: Context): String =
        SharedPreferencesHelper
            .getSharedPreferences(context)
            .getString(PREFERENCE_KEY, null)
            .orEmpty()
            .trim()

    fun set(
        context: Context,
        value: String,
    ) {
        SharedPreferencesHelper
            .getSharedPreferences(context)
            .edit()
            .putString(PREFERENCE_KEY, NativeCoreOptions.dsUsername(value))
            .apply()
    }
}
