package com.swordfish.lemuroid.app.mobile.feature.settings.general

import android.content.Context
import android.net.Uri
import android.os.Environment
import android.os.storage.StorageManager
import android.provider.DocumentsContract
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.navigation.NavController
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.main.MainRoute
import com.swordfish.lemuroid.app.mobile.feature.main.navigateToRoute
import com.swordfish.lemuroid.app.shared.covers.ArtworkType
import com.swordfish.lemuroid.app.shared.library.DownloadSettings
import com.swordfish.lemuroid.app.shared.library.LibraryIndexScheduler
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidCardSettingsGroup
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsList
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsPage
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsSwitch
import com.swordfish.lemuroid.app.utils.android.settings.booleanPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.indexPreferenceState
import com.swordfish.lemuroid.app.utils.android.stringListResource
import com.swordfish.lemuroid.lib.storage.MainFolder

/** NeoBandit: the games: rescanning, the ROMs folder, downloads, artwork, imports and BIOS files. */
@Composable
fun LibrarySettingsScreen(
    modifier: Modifier = Modifier,
    viewModel: SettingsViewModel,
    navController: NavController,
) {
    val state by viewModel.uiState.collectAsState(SettingsViewModel.State())
    val scanInProgress by viewModel.directoryScanInProgress.collectAsState(false)
    val indexingInProgress by viewModel.indexingInProgress.collectAsState(false)
    val context = LocalContext.current

    val currentDirectory = state.currentDirectory

    val currentDirectoryName =
        remember(state.currentDirectory) {
            runCatching {
                val uri = Uri.parse(currentDirectory)
                runCatching { folderPath(context, uri) }.getOrNull() ?: MainFolder.displayName(context, uri)
            }.getOrNull()
        }

    LemuroidSettingsPage(modifier = modifier) {
        LemuroidCardSettingsGroup(
            title = { Text(text = stringResource(id = R.string.settings_category_games_folders)) },
        ) {
            RomsFolderSettings(enabled = !indexingInProgress, currentCustomFolderName = currentDirectoryName)
            if (scanInProgress) {
                LemuroidSettingsMenuLink(
                    title = { Text(text = stringResource(id = R.string.stop)) },
                    subtitle = { Text(text = stringResource(id = R.string.library_index_notification_title)) },
                    onClick = { LibraryIndexScheduler.cancelLibrarySync(context) },
                )
            } else {
                LemuroidSettingsMenuLink(
                    title = { Text(text = stringResource(id = R.string.rescan)) },
                    subtitle = { Text(text = stringResource(id = R.string.settings_description_rescan)) },
                    onClick = { LibraryIndexScheduler.scheduleLibrarySync(context) },
                    enabled = !indexingInProgress,
                )
            }
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.settings_title_display_bios_info)) },
                subtitle = {
                    Text(text = stringResource(id = R.string.settings_description_display_bios_info))
                },
                enabled = !indexingInProgress,
                onClick = { navController.navigateToRoute(MainRoute.SETTINGS_BIOS) },
            )
        }
        LemuroidCardSettingsGroup(
            title = { Text(text = stringResource(id = R.string.settings_category_downloads)) },
        ) {
            DownloadsSetting(navController)
            LemuroidSettingsSwitch(
                state = booleanPreferenceState(DownloadSettings.PREF_WIFI_ONLY, DownloadSettings.DEFAULT_WIFI_ONLY),
                title = { Text(text = stringResource(id = R.string.settings_title_downloads_wifi_only)) },
                subtitle = { Text(text = stringResource(id = R.string.settings_description_downloads_wifi_only)) },
                onCheckedChange = {
                    // A core download waiting for Wi-Fi is scheduled again with the new choice.
                    LibraryIndexScheduler.cancelCoreUpdate(context.applicationContext)
                    LibraryIndexScheduler.scheduleCoreUpdate(context.applicationContext)
                },
            )
        }
        LemuroidCardSettingsGroup(
            title = { Text(text = stringResource(id = R.string.settings_category_artwork)) },
        ) {
            ArtworkTypeSetting()
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.settings_title_artwork_per_system)) },
                subtitle = { Text(text = stringResource(id = R.string.settings_description_artwork_per_system)) },
                onClick = { navController.navigateToRoute(MainRoute.SETTINGS_ARTWORK) },
            )
        }
        LemuroidCardSettingsGroup(
            title = { Text(text = stringResource(id = R.string.settings_category_other_emulators)) },
        ) {
            var showImportConfirmation by remember { mutableStateOf(false) }
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.settings_title_import_saves)) },
                subtitle = { Text(text = stringResource(id = R.string.settings_description_import_saves)) },
                onClick = { showImportConfirmation = true },
            )
            ImportSavesDialog(
                show = showImportConfirmation,
                onDismiss = { showImportConfirmation = false },
            )
            ImportRetroArchCoversSetting()
        }
    }
}

@Composable
internal fun ArtworkTypeSetting() {
    LemuroidSettingsList(
        state =
            indexPreferenceState(
                R.string.pref_key_artwork_type,
                ArtworkType.DEFAULT.prefValue,
                stringListResource(R.array.pref_key_artwork_type_values),
            ),
        title = { Text(text = stringResource(id = R.string.settings_title_artwork_type)) },
        items = stringListResource(R.array.pref_key_artwork_type_display_names),
    )
}

/** NeoBandit: opens the "Download resources" page. */
@Composable
private fun DownloadsSetting(navController: NavController) {
    LemuroidSettingsMenuLink(
        title = { Text(text = stringResource(id = R.string.downloads_title)) },
        subtitle = { Text(text = stringResource(id = R.string.downloads_description)) },
        onClick = { navController.navigateToRoute(MainRoute.SETTINGS_DOWNLOADS) },
    )
}

/**
 * NeoBandit: a folder's path as it is shown for NeoBandit/ROMS: "Games/ROMs" for a folder picked
 * on the internal storage, "SD card/ROMs" or "USB drive/ROMs" elsewhere. Null if it has no path.
 */
private fun folderPath(
    context: Context,
    uri: Uri,
): String? {
    val path =
        when (uri.scheme) {
            "content" -> {
                // Only the phone's storage provider has "volume:path" IDs.
                if (uri.authority != "com.android.externalstorage.documents") return null
                val id = runCatching { DocumentsContract.getTreeDocumentId(uri) }.getOrNull() ?: return null
                val volume = id.substringBefore(':')
                val inVolume = id.substringAfter(':', "")
                if (volume == "primary") inVolume else "${volumeName(context, volume)}/$inVolume"
            }

            "file" -> {
                val full = uri.path.orEmpty()
                val internal = Environment.getExternalStorageDirectory().path
                val other = Regex("^/storage/([^/]+)(/.*)?$").find(full)
                when {
                    full.startsWith(internal) -> full.removePrefix(internal)

                    full.startsWith("/storage/self/primary") -> full.removePrefix("/storage/self/primary")

                    full.startsWith(
                        "/storage/emulated/",
                    ) -> full.removePrefix("/storage/emulated/").substringAfter('/', "")

                    other != null -> "${volumeName(context, other.groupValues[1])}${other.groupValues[2]}"

                    else -> full
                }
            }

            else -> {
                null
            }
        }
    return path?.trim('/')?.takeIf { it.isNotEmpty() }
}

/** The system's name for a storage volume ("SanDisk SD card", "USB drive"), else its ID. */
private fun volumeName(
    context: Context,
    uuid: String,
): String {
    val storage = context.getSystemService(Context.STORAGE_SERVICE) as? StorageManager
    val volume = storage?.storageVolumes?.firstOrNull { it.uuid.equals(uuid, ignoreCase = true) }
    return volume?.getDescription(context)?.takeIf { it.isNotBlank() } ?: uuid
}
