package com.swordfish.lemuroid.app.shared.settings

import android.content.Context
import android.content.SharedPreferences
import com.swordfish.lemuroid.app.shared.library.LibraryIndexScheduler
import com.swordfish.lemuroid.app.shared.storage.cache.CacheCleanerWork
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import kotlin.concurrent.thread

class SettingsInteractor(
    private val context: Context,
    private val directoriesManager: DirectoriesManager,
) {
    fun changeLocalStorageFolder() {
        StorageFrameworkPickerLauncher.pickFolder(context)
    }

    fun resetAllSettings() {
        // Lemuroid-S: the chosen folders (and setup already done) are kept: clearing them emptied
        // the library and sent saves to app storage, though the dialog says saves are kept.
        @Suppress("DEPRECATION")
        resetKeeping(SharedPreferencesHelper.getLegacySharedPreferences(context))
        resetKeeping(SharedPreferencesHelper.getSharedPreferences(context))
        LibraryIndexScheduler.scheduleLibrarySync(context.applicationContext)
        CacheCleanerWork.enqueueCleanCacheAll(context.applicationContext)
        // Hundreds of MB: not on the main thread.
        thread(name = "delete-cores") { deleteDownloadedCores() }
    }

    private fun resetKeeping(preferences: SharedPreferences) {
        val keep = KEPT_KEYS.map { context.getString(it) }.toSet() + KEPT_RAW_KEYS
        val kept = preferences.all.filterKeys { it in keep }
        val editor = preferences.edit().clear()
        kept.forEach { (key, value) ->
            when (value) {
                is String -> editor.putString(key, value)
                is Boolean -> editor.putBoolean(key, value)
                is Int -> editor.putInt(key, value)
                is Long -> editor.putLong(key, value)
                is Float -> editor.putFloat(key, value)
                is Set<*> -> editor.putStringSet(key, value.filterIsInstance<String>().toSet())
            }
        }
        editor.apply()
    }

    private fun deleteDownloadedCores() {
        directoriesManager
            .getCoresDirectory()
            .listFiles()
            ?.forEach { runCatching { it.deleteRecursively() } }
    }

    private companion object {
        val KEPT_KEYS =
            listOf(
                com.swordfish.lemuroid.lib.R.string.pref_key_main_folder,
                com.swordfish.lemuroid.lib.R.string.pref_key_main_folder_tree,
                com.swordfish.lemuroid.lib.R.string.pref_key_extenral_folder,
                com.swordfish.lemuroid.lib.R.string.pref_key_legacy_external_folder,
                com.swordfish.lemuroid.lib.R.string.pref_key_roms_location,
                com.swordfish.lemuroid.lib.R.string.pref_key_saves_location,
                com.swordfish.lemuroid.lib.R.string.pref_key_saves_custom_folder,
                com.swordfish.lemuroid.R.string.pref_key_retroarch_folder,
                com.swordfish.lemuroid.R.string.pref_key_first_launch_setup_done,
                com.swordfish.lemuroid.R.string.pref_key_tv_first_launch_setup,
                com.swordfish.lemuroid.R.string.pref_key_duplicate_folders_merged,
            )
        val KEPT_RAW_KEYS = setOf("roms_folder_nomedia_done")
    }
}
