package com.swordfish.lemuroid.app.shared.settings

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Bundle
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.shared.library.LibraryIndexScheduler
import com.swordfish.lemuroid.app.shared.storage.FolderPickerContract
import com.swordfish.lemuroid.app.utils.android.displayErrorDialog
import com.swordfish.lemuroid.lib.android.RetrogradeActivity
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import com.swordfish.lemuroid.lib.storage.FileFolders
import javax.inject.Inject

class StorageFrameworkPickerLauncher : RetrogradeActivity() {
    @Inject
    lateinit var directoriesManager: DirectoriesManager

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        if (savedInstanceState == null) {
            try {
                folderPicker.launch(null)
            } catch (e: Exception) {
                showStorageAccessFrameworkNotSupportedDialog()
            }
        }
    }

    private fun showStorageAccessFrameworkNotSupportedDialog() {
        val message = getString(R.string.dialog_saf_not_found, directoriesManager.createInternalRomsDirectory())
        val actionLabel = getString(R.string.ok)
        displayErrorDialog(message, actionLabel) { finish() }
    }

    // NeoBandit: folder picker result through the activity result API (was onActivityResult).
    private val folderPicker =
        registerForActivityResult(FolderPickerContract()) { folder -> onFolderPicked(folder) }

    private fun onFolderPicked(newValue: Uri?) {
        if (newValue != null) {
            val sharedPreferences = SharedPreferencesHelper.getLegacySharedPreferences(this)
            val preferenceKey = getString(com.swordfish.lemuroid.lib.R.string.pref_key_extenral_folder)

            val currentValue: String? = sharedPreferences.getString(preferenceKey, null)

            if (newValue.toString() != currentValue) {
                updatePersistableUris(newValue)

                sharedPreferences.edit().apply {
                    this.putString(preferenceKey, newValue.toString())
                    this.apply()
                }
            }

            RomsFolder.onCustomFolderPicked(applicationContext)
            LibraryIndexScheduler.scheduleLibrarySync(applicationContext)
            setResult(RESULT_OK)
        }
        finish()
    }

    private fun updatePersistableUris(uri: Uri) {
        // Keep the permissions for the NeoBandit folder and RetroArch thumbnails folder, if chosen.
        val preferences = SharedPreferencesHelper.getSharedPreferences(this)
        val keptFolders =
            setOfNotNull(
                preferences.getString(getString(com.swordfish.lemuroid.lib.R.string.pref_key_main_folder_tree), null),
                preferences.getString(getString(R.string.pref_key_retroarch_folder), null),
            )

        // Only folders: picked images (custom covers) keep their access.
        contentResolver.persistedUriPermissions
            .filter { it.isReadPermission }
            .filter { android.provider.DocumentsContract.isTreeUri(it.uri) }
            .filter { it.uri != uri }
            .filter { it.uri.toString() !in keptFolders }
            .forEach {
                val flags =
                    Intent.FLAG_GRANT_READ_URI_PERMISSION or
                        (if (it.isWritePermission) Intent.FLAG_GRANT_WRITE_URI_PERMISSION else 0)
                contentResolver.releasePersistableUriPermission(it.uri, flags)
            }

        // Those of the app's own picker have no access to keep.
        if (FileFolders.file(uri) != null) return
        val readWrite = Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_WRITE_URI_PERMISSION
        runCatching { contentResolver.takePersistableUriPermission(uri, readWrite) }
            .onFailure { contentResolver.takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION) }
    }

    companion object {
        /** Its result is RESULT_OK once a folder was chosen. */
        fun intent(context: Context) = Intent(context, StorageFrameworkPickerLauncher::class.java)

        fun pickFolder(context: Context) = context.startActivity(intent(context))
    }
}
