package com.swordfish.lemuroid.app.mobile.feature.settings.general

import android.Manifest
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Build
import android.os.Environment
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import com.alorma.compose.settings.storage.base.SettingValueState
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.shared.notices.AppNotices
import com.swordfish.lemuroid.app.shared.saves.SavesMoveWork
import com.swordfish.lemuroid.app.shared.settings.RomsFolder
import com.swordfish.lemuroid.app.shared.settings.StorageFrameworkPickerLauncher
import com.swordfish.lemuroid.app.shared.settings.launchPicker
import com.swordfish.lemuroid.app.shared.storage.FolderPickerContract
import com.swordfish.lemuroid.app.tv.shared.TVHelper
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsList
import com.swordfish.lemuroid.app.utils.android.settings.indexPreferenceState
import com.swordfish.lemuroid.app.utils.android.stringListResource
import com.swordfish.lemuroid.lib.storage.FileFolders
import com.swordfish.lemuroid.lib.storage.MainFolder
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/** Android's folder picker opens at the root of the phone's storage, where "NeoBandit" should go. */
private val STORAGE_ROOT: Uri = Uri.parse("content://com.android.externalstorage.documents/document/primary%3A")

/**
 * Returns a function that makes the NeoBandit folder in the device's storage, up to Android 10. Newer versions only
 * let apps write to a folder there that the user picked, so it opens the folder picker to choose (or create) it, as
 * it always does to change the folder. [onChosen] runs once it's set (callers then move existing files into it).
 */
@Composable
fun rememberMainFolderPicker(
    explainFirst: Boolean = true,
    onChosen: () -> Unit = { },
): () -> Unit {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val use = { uri: Uri ->
        scope.launch {
            val chosen = withContext(Dispatchers.IO) { useMainFolder(context, uri) }
            if (!chosen) {
                AppNotices.show(context, R.string.main_folder_failed, problem = true)
                return@launch
            }
            onChosen()
        }
        Unit
    }
    val launcher = rememberLauncherForActivityResult(FolderPickerContract()) { uri -> if (uri != null) use(uri) }
    // Android's picker can't create the folder for us: explain that first, then open the picker.
    var showExplanation by remember { mutableStateOf(false) }
    val pick = {
        if (explainFirst && !TVHelper.usesOwnFolderPicker(context)) {
            showExplanation = true
        } else {
            launcher.launchPicker(context, STORAGE_ROOT)
        }
    }
    // Up to Android 10 the storage permission is enough for the app to make the folder by itself.
    val permission =
        rememberLauncherForActivityResult(ActivityResultContracts.RequestPermission()) { granted ->
            when {
                granted -> use(FileFolders.treeUri(context, Environment.getExternalStorageDirectory()))
                TVHelper.isSAFSupported(context) -> pick()
                else -> AppNotices.show(context, R.string.storage_permission_denied, problem = true)
            }
        }
    if (showExplanation) {
        AlertDialog(
            onDismissRequest = { showExplanation = false },
            title = { Text(text = stringResource(R.string.main_folder_card_title)) },
            text = { Text(text = stringResource(R.string.main_folder_dialog_message)) },
            confirmButton = {
                TextButton(
                    onClick = {
                        showExplanation = false
                        launcher.launchPicker(context, STORAGE_ROOT)
                    },
                ) {
                    Text(text = stringResource(R.string.main_folder_dialog_ok))
                }
            },
        )
    }
    return {
        if (Build.VERSION.SDK_INT <= Build.VERSION_CODES.Q && !MainFolder(context).isSet()) {
            permission.launch(Manifest.permission.WRITE_EXTERNAL_STORAGE)
        } else {
            pick()
        }
    }
}

private fun useMainFolder(
    context: Context,
    treeUri: Uri,
): Boolean {
    val readWrite = Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_WRITE_URI_PERMISSION
    runCatching { context.contentResolver.takePersistableUriPermission(treeUri, readWrite) }
    val chosen = runCatching { MainFolder(context).setFromPickedTree(treeUri) }.getOrDefault(false)
    // Saves made while no folder was available move into it.
    if (chosen) SavesMoveWork.enqueue(context.applicationContext)
    return chosen
}

/**
 * "Select ROMS folder": NeoBandit/ROMS or a custom folder. One entry: the selected option shows
 * where ROMs are, and choosing "Custom folder" (again) opens the folder picker.
 */
@Composable
fun RomsFolderSettings(
    enabled: Boolean = true,
    currentCustomFolderName: String? = null,
) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val values = stringListResource(R.array.pref_key_roms_location_values)
    // A ROMs folder picked before this option existed counts as a custom folder.
    val defaultLocation =
        if (currentCustomFolderName != null) RomsFolder.LOCATION_CUSTOM else RomsFolder.LOCATION_MAIN
    val storedLocation =
        indexPreferenceState(
            com.swordfish.lemuroid.lib.R.string.pref_key_roms_location,
            defaultLocation,
            values,
        )
    // Only shows the stored choice: it is saved once the folder is in use (useMainRomsFolder, or
    // RomsFolder.onCustomFolderPicked), so cancelling the folder picker keeps the previous folder.
    val location =
        remember(storedLocation) {
            object : SettingValueState<Int> {
                override var value: Int
                    get() = storedLocation.value
                    set(_) {}

                override fun reset() {}
            }
        }

    // NeoBandit/ROMS needs the NeoBandit folder, which may not have been chosen yet.
    val mainFolderPicker = rememberMainFolderPicker { scope.launch { useMainRomsFolder(context) } }
    val isCustom = values.getOrNull(location.value) == RomsFolder.LOCATION_CUSTOM
    val customName = currentCustomFolderName?.takeIf { isCustom }
    val items =
        listOf(
            stringResource(R.string.roms_option_main),
            // "Custom folder" over the chosen folder's name; picking it again chooses another one.
            if (isCustom) {
                stringResource(R.string.roms_option_custom)
            } else {
                stringResource(R.string.folder_option_custom)
            },
        )

    LemuroidSettingsList(
        enabled = enabled,
        state = location,
        title = { Text(text = stringResource(R.string.select_roms_folder)) },
        items = items,
        itemSubtitles = listOf(MAIN_ROMS_PATH, customName),
        onItemSelected = { index, _ ->
            when (values[index]) {
                RomsFolder.LOCATION_MAIN -> {
                    if (MainFolder(context).isSet()) scope.launch { useMainRomsFolder(context) } else mainFolderPicker()
                }

                RomsFolder.LOCATION_CUSTOM -> {
                    StorageFrameworkPickerLauncher.pickFolder(context)
                }
            }
        },
    )
}

/** Uses NeoBandit/ROMS, or tells the user the NeoBandit folder has to be chosen first. */
suspend fun useMainRomsFolder(context: Context) {
    if (!RomsFolder.useMainFolder(context)) {
        AppNotices.show(context, R.string.main_folder_required, problem = true)
    }
}

/** Where the NeoBandit ROMs folder is, shown under its name. */
private const val MAIN_ROMS_PATH = "NeoBandit/ROMS"
