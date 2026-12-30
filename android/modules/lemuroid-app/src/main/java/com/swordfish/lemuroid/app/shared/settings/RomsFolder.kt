package com.swordfish.lemuroid.app.shared.settings

import android.content.Context
import android.net.Uri
import com.swordfish.lemuroid.app.shared.library.LibraryIndexScheduler
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.lemuroid.lib.storage.DocumentFolder
import com.swordfish.lemuroid.lib.storage.MainFolder
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import timber.log.Timber
import java.io.File

/** "Select ROMS folder": NeoBandit/ROMS or a custom folder, with ES-DE style system subfolders. */
object RomsFolder {
    const val LOCATION_MAIN = "main"
    const val LOCATION_CUSTOM = "custom"

    /** Uses NeoBandit/ROMS as the ROMs folder. Returns false if the NeoBandit folder isn't chosen yet. */
    suspend fun useMainFolder(context: Context): Boolean =
        withContext(Dispatchers.IO) {
            val roms = MainFolder(context).folder(MainFolder.ROMS) ?: return@withContext false
            // The system folders are created by the library scan (with its notification), not here.
            setRomsFolder(context, roms.uri, LOCATION_MAIN)
            true
        }

    /** Called after the user picked a custom ROMs folder with Android's folder picker. */
    fun onCustomFolderPicked(context: Context) {
        // The library scan adds missing system folders, if the folder is organized in them.
        setLocation(context, LOCATION_CUSTOM)
    }

    /** True once a ROMs folder (NeoBandit/ROMS or a custom one) has been chosen. */
    fun isSet(context: Context): Boolean = current(context) != null

    /** Its address, or null. */
    @Suppress("DEPRECATION")
    fun current(context: Context): String? =
        SharedPreferencesHelper
            .getLegacySharedPreferences(context)
            .getString(context.getString(com.swordfish.lemuroid.lib.R.string.pref_key_extenral_folder), null)

    /** True if the ROMs folder is NeoBandit/ROMS (the default) rather than a custom folder. */
    fun isMainLocation(context: Context): Boolean {
        val location =
            SharedPreferencesHelper
                .getSharedPreferences(context)
                .getString(context.getString(com.swordfish.lemuroid.lib.R.string.pref_key_roms_location), null)
        return location == LOCATION_MAIN
    }

    /**
     * NeoBandit: a ".nomedia" file in NeoBandit/ROMS, so media apps skip it and its system folders.
     * Once per folder (run before each library scan). Never in a custom ROMs folder: it could be the
     * root of a memory card, and every photo and video below it would disappear from the gallery.
     */
    fun ensureNoMedia(context: Context) {
        if (!isMainLocation(context)) return
        val folder = romsDocumentFolder(context) ?: return
        MainFolder.ensureNoMedia(context, folder, PREF_NOMEDIA_DONE)
    }

    private fun romsDocumentFolder(context: Context): DocumentFolder? {
        @Suppress("DEPRECATION")
        val folderUri =
            SharedPreferencesHelper
                .getLegacySharedPreferences(context)
                .getString(context.getString(com.swordfish.lemuroid.lib.R.string.pref_key_extenral_folder), null)
                ?.let { Uri.parse(it) } ?: return null
        return runCatching {
            val documentUri =
                if (android.provider.DocumentsContract.isDocumentUri(context, folderUri)) {
                    folderUri
                } else {
                    android.provider.DocumentsContract.buildDocumentUriUsingTree(
                        folderUri,
                        android.provider.DocumentsContract.getTreeDocumentId(folderUri),
                    )
                }
            DocumentFolder(context.contentResolver, documentUri)
        }.getOrNull()
    }

    /**
     * The app's own ROMs folder, with a folder per console: scanned too, and the only one on TVs where none can be
     * chosen.
     */
    fun prepareAppFolder(context: Context): File {
        val roms = DirectoriesManager(context.applicationContext).createInternalRomsDirectory()
        // Folders from earlier versions in other capitals (e.g. "gba") are kept: no "GBA" next to them.
        val existing = roms.list()?.map { it.lowercase() }?.toSet() ?: emptySet()
        MainFolder.visibleRomFolders().filter { it.lowercase() !in existing }.forEach { File(roms, it).mkdirs() }
        return roms
    }

    private const val PREF_NOMEDIA_DONE = "roms_folder_nomedia_done"

    /**
     * Adds folders for systems added since the ROMs folder was set up (run before each library scan).
     * A custom ROMs folder only gets them if it is already organized in system folders.
     */
    fun createMissingSystemFolders(context: Context) {
        val location =
            SharedPreferencesHelper
                .getSharedPreferences(context)
                .getString(context.getString(com.swordfish.lemuroid.lib.R.string.pref_key_roms_location), null)

        @Suppress("DEPRECATION")
        val folderUri =
            SharedPreferencesHelper
                .getLegacySharedPreferences(context)
                .getString(context.getString(com.swordfish.lemuroid.lib.R.string.pref_key_extenral_folder), null)
                ?.let { Uri.parse(it) } ?: return
        val documentUri =
            if (android.provider.DocumentsContract.isDocumentUri(context, folderUri)) {
                folderUri
            } else {
                android.provider.DocumentsContract.buildDocumentUriUsingTree(
                    folderUri,
                    android.provider.DocumentsContract.getTreeDocumentId(folderUri),
                )
            }
        runCatching {
            MainFolder.createMissingSystemFolders(
                DocumentFolder(context.contentResolver, documentUri),
                onlyIfOrganized = location != LOCATION_MAIN,
            )
        }.onFailure { Timber.w(it, "Could not create system folders") }
    }

    private fun setRomsFolder(
        context: Context,
        folderUri: Uri,
        location: String,
    ) {
        @Suppress("DEPRECATION")
        SharedPreferencesHelper
            .getLegacySharedPreferences(context)
            .edit()
            .putString(
                context.getString(com.swordfish.lemuroid.lib.R.string.pref_key_extenral_folder),
                folderUri.toString(),
            ).apply()
        setLocation(context, location)
        LibraryIndexScheduler.scheduleLibrarySync(context.applicationContext)
    }

    private fun setLocation(
        context: Context,
        location: String,
    ) {
        SharedPreferencesHelper
            .getSharedPreferences(context)
            .edit()
            .putString(context.getString(com.swordfish.lemuroid.lib.R.string.pref_key_roms_location), location)
            .apply()
    }
}
