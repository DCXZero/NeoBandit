package com.swordfish.lemuroid.lib.preferences

import android.content.Context
import android.content.SharedPreferences
import androidx.preference.PreferenceManager
import com.frybits.harmony.getHarmonySharedPreferences
import com.swordfish.lemuroid.common.preferences.SharedPreferencesDataStore
import com.swordfish.lemuroid.lib.R

object SharedPreferencesHelper {
    fun getSharedPreferences(context: Context): SharedPreferences =
        context.getHarmonySharedPreferences(context.getString(R.string.pref_file_harmony_options))

    /** NeoBandit: what Google Drive save sync last agreed on for each file (multi-process safe). */
    fun getSaveSyncStatePreferences(context: Context): SharedPreferences =
        context.getHarmonySharedPreferences("save_sync_state")

    /** NeoBandit: the Google sign-in of the GitHub version (never in Android's backups: backup_rules.xml). */
    fun getDriveAccountPreferences(context: Context): SharedPreferences =
        context.getHarmonySharedPreferences("google_drive_account")

    fun getSharedPreferencesDataStore(context: Context): SharedPreferencesDataStore =
        SharedPreferencesDataStore(getSharedPreferences(context))

    /** Default shared preferences does not work with multi-process. It's currently used only for
     *  stored directory which are only read in the main process.*/
    @Deprecated("Uses standard preference manager. This is not supported in multi-processes.")
    fun getLegacySharedPreferences(context: Context): SharedPreferences =
        PreferenceManager.getDefaultSharedPreferences(context)
}
