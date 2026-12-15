package com.swordfish.lemuroid.app.mobile.feature.settings.general

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.widget.Toast
import androidx.activity.compose.rememberLauncherForActivityResult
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
import com.swordfish.lemuroid.app.shared.saves.SavesMoveWork
import com.swordfish.lemuroid.app.shared.settings.RomsFolder
import com.swordfish.lemuroid.app.shared.settings.StorageFrameworkPickerLauncher
import com.swordfish.lemuroid.app.shared.settings.launchPicker
import com.swordfish.lemuroid.app.shared.storage.FolderPickerContract
import com.swordfish.lemuroid.app.utils.android.ComposableLifecycle
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsList
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink
import com.swordfish.lemuroid.app.utils.android.settings.indexPreferenceState
import com.swordfish.lemuroid.app.utils.android.stringListResource
import com.swordfish.lemuroid.lib.storage.MainFolder
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

/** Android's folder picker opens at the root of the phone's storage, where "Lemuroid-S" should go. */
private val STORAGE_ROOT: Uri = Uri.parse("content://com.android.externalstorage.documents/document/primary%3A")

/**
 * Returns a function that opens Android's folder picker to choose (or create) the Lemuroid-S folder.
 * Android only lets apps write to a folder in phone storage that the user picked, so this is a
 * one-time step. [onChosen] runs once it's set (callers then move existing files into it).
 */
@Composable
fun rememberMainFolderPicker(
    explainFirst: Boolean = true,
    onChosen: () -> Unit = { },
): () -> Unit {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val launcher =
        rememberLauncherForActivityResult(FolderPickerContract()) { uri ->
            if (uri == null) return@rememberLauncherForActivityResult
            scope.launch {
                val chosen = withContext(Dispatchers.IO) { useMainFolder(context, uri) }
                if (!chosen) {
                    Toast.makeText(context, R.string.main_folder_failed, Toast.LENGTH_LONG).show()
                    return@launch
                }
                onChosen()
            }
        }
    // Android's picker can't create the folder for us: explain that first, then open the picker.
    var showExplanation by remember { mutableStateOf(false) }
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
        if (explainFirst) showExplanation = true else launcher.launchPicker(context, STORAGE_ROOT)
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

/** Shows the Lemuroid-S folder (normally in storage root) and lets the user choose it again. */
@Composable
fun MainFolderSetting() {
    val context = LocalContext.current
    var isSet by remember { mutableStateOf(MainFolder(context).isSet()) }
    ComposableLifecycle { _, _ -> isSet = MainFolder(context).isSet() }
    val scope = rememberCoroutineScope()
    val picker =
        rememberMainFolderPicker {
            isSet = true
            // ROMs in Lemuroid-S/ROMS are then read from the new folder.
            scope.launch { if (RomsFolder.isMainLocation(context)) RomsFolder.useMainFolder(context) }
        }

    LemuroidSettingsMenuLink(
        title = { Text(text = stringResource(R.string.main_folder_setting_title)) },
        subtitle = {
            Text(text = if (isSet) MainFolder.FOLDER_NAME else stringResource(R.string.main_folder_not_set))
        },
        onClick = picker,
    )
}

/**
 * "Select ROMS folder": Lemuroid-S/ROMS or a custom folder. One entry: the selected option shows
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
                RomsFolder.LOCATION_MAIN -> scope.launch { useMainRomsFolder(context) }
                RomsFolder.LOCATION_CUSTOM -> StorageFrameworkPickerLauncher.pickFolder(context)
            }
        },
    )
}

/** Uses Lemuroid-S/ROMS, or tells the user the Lemuroid-S folder has to be chosen first. */
suspend fun useMainRomsFolder(context: Context) {
    if (!RomsFolder.useMainFolder(context)) {
        Toast.makeText(context, R.string.main_folder_required, Toast.LENGTH_LONG).show()
    }
}

/** Where the Lemuroid-S ROMs folder is, shown under its name. */
private const val MAIN_ROMS_PATH = "Lemuroid-S/ROMS"
