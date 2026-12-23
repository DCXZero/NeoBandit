package com.swordfish.lemuroid.app.mobile.feature.settings.general

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Build
import android.os.Environment
import android.os.storage.StorageManager
import android.provider.DocumentsContract
import android.provider.Settings
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.navigation.NavController
import com.alorma.compose.settings.storage.memory.rememberMemoryIntSettingState
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.gamemenu.FramerateDialogHeader
import com.swordfish.lemuroid.app.mobile.feature.gamemenu.framerateModeNames
import com.swordfish.lemuroid.app.mobile.feature.main.AppUpdateRequests
import com.swordfish.lemuroid.app.mobile.feature.main.FirstLaunchSetup
import com.swordfish.lemuroid.app.mobile.feature.main.MainRoute
import com.swordfish.lemuroid.app.mobile.feature.main.navigateToRoute
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_DEFAULT
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_PRESETS
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_WALLPAPER
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.APP_COLOR_WALLPAPER_VIVID
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LocalDarkTheme
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.THEME_SYSTEM
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.WarningBox
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.appColorScheme
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.defaultAppColor
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.rememberIsTV
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.wallpaperColorsSupported
import com.swordfish.lemuroid.app.shared.covers.ArtworkType
import com.swordfish.lemuroid.app.shared.library.DownloadSettings
import com.swordfish.lemuroid.app.shared.library.LibraryIndexScheduler
import com.swordfish.lemuroid.app.shared.settings.OrientationSettings
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidCardSettingsGroup
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsList
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsPage
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsSlider
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsSwitch
import com.swordfish.lemuroid.app.utils.android.settings.booleanPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.indexPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.intPreferenceState
import com.swordfish.lemuroid.app.utils.android.stringListResource
import com.swordfish.lemuroid.ext.feature.update.AppUpdater
import com.swordfish.lemuroid.lib.storage.MainFolder

@Composable
fun SettingsScreen(
    modifier: Modifier = Modifier,
    viewModel: SettingsViewModel,
    navController: NavController,
) {
    val state =
        viewModel.uiState
            .collectAsState(SettingsViewModel.State())
            .value

    val scanInProgress =
        viewModel.directoryScanInProgress
            .collectAsState(false)
            .value

    val indexingInProgress =
        viewModel.indexingInProgress
            .collectAsState(false)
            .value

    // Lemuroid-S: Library, Appearance, Video and Sound, Saves, Controls, More.
    LemuroidSettingsPage(modifier = modifier) {
        LibrarySettings(
            state = state,
            indexingInProgress = indexingInProgress,
            scanInProgress = scanInProgress,
            navController = navController,
        )
        AppearanceSettings(navController)
        VideoAndSoundSettings(navController)
        SavesSettings(isSaveSyncSupported = state.isSaveSyncSupported, navController = navController)
        ControlsSettings(navController)
        MoreSettings(indexingInProgress = indexingInProgress, navController = navController)
    }
}

/** Lemuroid-S: the emulator cores (BIOS files, their settings), advanced settings, app updates, About. */
@Composable
private fun MoreSettings(
    indexingInProgress: Boolean,
    navController: NavController,
) {
    val context = LocalContext.current
    LemuroidCardSettingsGroup(
        title = { Text(text = stringResource(id = R.string.settings_category_more)) },
    ) {
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.settings_title_display_bios_info)) },
            subtitle = {
                Text(text = stringResource(id = R.string.settings_description_display_bios_info))
            },
            enabled = !indexingInProgress,
            onClick = { navController.navigateToRoute(MainRoute.SETTINGS_BIOS) },
        )
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.settings_title_core_settings)) },
            subtitle = { Text(text = stringResource(id = R.string.settings_description_core_settings)) },
            onClick = { navController.navigateToRoute(MainRoute.SETTINGS_CORES) },
        )
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.settings_title_advanced_settings)) },
            subtitle = {
                Text(text = stringResource(id = R.string.settings_description_advanced_settings))
            },
            onClick = { navController.navigateToRoute(MainRoute.SETTINGS_ADVANCED) },
        )
        // Lemuroid-S: GitHub version only (Google Play updates the app itself).
        val updater = remember { AppUpdater(context.applicationContext) }
        if (updater.isSupported) {
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.settings_title_check_updates)) },
                subtitle = { Text(text = stringResource(id = R.string.settings_description_check_updates)) },
                onClick = { AppUpdateRequests.manualCheck.tryEmit(Unit) },
            )
            LemuroidSettingsList(
                state =
                    indexPreferenceState(
                        AppUpdater.PREF_FREQUENCY,
                        AppUpdater.DEFAULT_FREQUENCY,
                        stringListResource(R.array.pref_key_update_frequency_values),
                    ),
                title = { Text(text = stringResource(id = R.string.settings_title_update_frequency)) },
                items = stringListResource(R.array.pref_key_update_frequency_display_names),
            )
        }
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.settings_title_about)) },
            subtitle = { Text(text = stringResource(id = R.string.settings_description_about)) },
            onClick = { navController.navigateToRoute(MainRoute.SETTINGS_ABOUT) },
        )
    }
}

/**
 * Lemuroid-S: controllers, rumble and fast-forward (its own page), then on phones the touch controls: the
 * fast-forward and turbo buttons (their own page), touch vibration and tilt.
 */
@Composable
private fun ControlsSettings(navController: NavController) {
    LemuroidCardSettingsGroup(
        title = { Text(text = stringResource(id = R.string.settings_category_controls)) },
    ) {
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.settings_title_gamepad_settings)) },
            subtitle = {
                Text(text = stringResource(id = R.string.settings_description_gamepad_settings))
            },
            onClick = { navController.navigateToRoute(MainRoute.SETTINGS_INPUT_DEVICES) },
        )
        // Controllers that can rumble vibrate; with no controller connected, the phone does.
        val rumble = booleanPreferenceState(R.string.pref_key_enable_rumble, true)
        LemuroidSettingsSwitch(
            state = rumble,
            title = { Text(text = stringResource(id = R.string.settings_title_enable_rumble)) },
            subtitle = { Text(text = stringResource(id = R.string.settings_description_enable_rumble)) },
        )
        LemuroidSettingsSlider(
            state =
                intPreferenceState(
                    key = stringResource(id = R.string.pref_key_rumble_strength),
                    default = SettingsManager.DEFAULT_RUMBLE_STRENGTH_STEPS,
                ),
            steps = 9,
            valueRange = 0f..10f,
            enabled = rumble.value,
            title = { Text(text = stringResource(R.string.settings_title_rumble_strength)) },
            valueLabels = List(11) { "${it * 10}%" },
        )
        // TVs have no touch controls.
        val isTV = rememberIsTV()
        if (!isTV) {
            LemuroidSettingsList(
                state =
                    indexPreferenceState(
                        R.string.pref_key_haptic_feedback_mode,
                        "press",
                        stringListResource(R.array.pref_key_haptic_feedback_mode_values),
                    ),
                title = {
                    Text(text = stringResource(id = R.string.settings_title_enable_touch_feedback))
                },
                items = stringListResource(R.array.pref_key_haptic_feedback_mode_display_names),
            )
        }
        val speedNames = stringListResource(R.array.pref_key_fast_forward_speed_display_names)
        val speed =
            indexPreferenceState(
                R.string.pref_key_fast_forward_speed,
                SettingsManager.DEFAULT_FAST_FORWARD_SPEED,
                stringListResource(R.array.pref_key_fast_forward_speed_values),
            )
        val audioNames = stringListResource(R.array.pref_key_fast_forward_audio_display_names)
        val audio =
            indexPreferenceState(
                R.string.pref_key_fast_forward_audio,
                SettingsManager.DEFAULT_FAST_FORWARD_AUDIO,
                stringListResource(R.array.pref_key_fast_forward_audio_values),
            )
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.settings_category_fast_forward)) },
            subtitle = {
                Text(text = "${speedNames.getOrElse(speed.value) { "" }} · ${audioNames.getOrElse(audio.value) { "" }}")
            },
            onClick = { navController.navigateToRoute(MainRoute.SETTINGS_FAST_FORWARD) },
        )
        if (!isTV) {
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.touch_buttons_title)) },
                subtitle = { Text(text = stringResource(id = R.string.touch_buttons_description)) },
                onClick = { navController.navigateToRoute(MainRoute.SETTINGS_TOUCH_BUTTONS) },
            )
            LemuroidSettingsSlider(
                state =
                    intPreferenceState(
                        key = stringResource(id = R.string.pref_key_tilt_sensitivity_index),
                        default = 6,
                    ),
                steps = 9,
                valueRange = 0f..10f,
                enabled = true,
                title = { Text(text = stringResource(R.string.settings_title_tilt_sensitivity)) },
            )
        }
    }
}

/** Lemuroid-S: autosave, importing and syncing saves. */
@Composable
private fun SavesSettings(
    isSaveSyncSupported: Boolean,
    navController: NavController,
) {
    LemuroidCardSettingsGroup(
        title = { Text(text = stringResource(id = R.string.settings_category_saves)) },
    ) {
        var showAutosaveWarning by remember { mutableStateOf(false) }
        LemuroidSettingsSwitch(
            state = booleanPreferenceState(R.string.pref_key_autosave, true),
            title = { Text(text = stringResource(id = R.string.settings_title_enable_autosave)) },
            subtitle = { Text(text = stringResource(id = R.string.settings_description_enable_autosave)) },
            onCheckedChange = { if (it) showAutosaveWarning = true },
        )
        if (showAutosaveWarning) {
            AutosaveWarningDialog(onDismiss = { showAutosaveWarning = false })
        }
        LemuroidSettingsList(
            state =
                indexPreferenceState(
                    R.string.pref_key_periodic_autosave_minutes,
                    "30",
                    stringListResource(R.array.pref_key_periodic_autosave_values),
                ),
            title = { Text(text = stringResource(id = R.string.settings_title_periodic_autosave)) },
            items = stringListResource(R.array.pref_key_periodic_autosave_display_names),
        )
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
        if (isSaveSyncSupported) {
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.settings_title_save_sync)) },
                subtitle = {
                    Text(text = stringResource(id = R.string.settings_description_save_sync))
                },
                onClick = { navController.navigateToRoute(MainRoute.SETTINGS_SAVE_SYNC) },
            )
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

/** Lemuroid-S: how the app looks and opens, and the games' artwork. */
@Composable
private fun AppearanceSettings(navController: NavController) {
    LemuroidCardSettingsGroup(
        title = { Text(text = stringResource(id = R.string.settings_category_appearance)) },
    ) {
        // Lemuroid-S: the TV interface has no portrait mode or system bars to hide.
        val isTV = rememberIsTV()
        LemuroidSettingsSwitch(
            state = booleanPreferenceState(R.string.pref_key_open_last_game, false),
            title = { Text(text = stringResource(id = R.string.settings_title_open_last_game)) },
            subtitle = { Text(text = stringResource(id = R.string.settings_description_open_last_game)) },
        )
        LemuroidSettingsList(
            state =
                indexPreferenceState(
                    R.string.pref_key_start_screen,
                    "home",
                    stringListResource(R.array.pref_key_start_screen_values),
                ),
            title = { Text(text = stringResource(id = R.string.settings_title_start_screen)) },
            items = stringListResource(R.array.pref_key_start_screen_display_names),
        )
        ThemeSetting(navController)
        ArtworkTypeSetting()
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.settings_title_artwork_per_system)) },
            subtitle = { Text(text = stringResource(id = R.string.settings_description_artwork_per_system)) },
            onClick = { navController.navigateToRoute(MainRoute.SETTINGS_ARTWORK) },
        )
        ImportRetroArchCoversSetting()
        if (!isTV) {
            LemuroidSettingsSwitch(
                state = booleanPreferenceState(R.string.pref_key_enable_immersive_mode, false),
                title = { Text(text = stringResource(id = R.string.settings_title_immersive_mode)) },
                subtitle = { Text(text = stringResource(id = R.string.settings_description_immersive_mode)) },
            )
            LemuroidSettingsSwitch(
                state = booleanPreferenceState(R.string.pref_key_menus_portrait, true),
                title = { Text(text = stringResource(id = R.string.settings_title_menus_portrait)) },
                subtitle = { Text(text = stringResource(id = R.string.settings_description_menus_portrait)) },
            )
        }
        // Lemuroid-S: Android 13+ lets each app have its own language; this opens that page.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            val context = LocalContext.current
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.settings_title_language)) },
                subtitle = { Text(text = stringResource(id = R.string.settings_description_language)) },
                onClick = {
                    val pkg = Uri.fromParts("package", context.packageName, null)
                    // Some Android 13 builds (TV, Go) lack the per-app language page.
                    runCatching { context.startActivity(Intent(Settings.ACTION_APP_LOCALE_SETTINGS, pkg)) }
                        .recoverCatching {
                            context.startActivity(Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, pkg))
                        }
                },
            )
        }
    }
}

/** Lemuroid-S: opens the Theme page; shows the current theme and color. */
@Composable
private fun ThemeSetting(navController: NavController) {
    val context = LocalContext.current
    val themeValues = stringListResource(R.array.pref_key_theme_values)
    val themeNames = stringListResource(R.array.pref_key_theme_display_names)
    val theme = indexPreferenceState(R.string.pref_key_theme, THEME_SYSTEM, themeValues)
    val presetNames = stringListResource(R.array.app_color_preset_names)
    val colorValues =
        listOf(APP_COLOR_DEFAULT, APP_COLOR_WALLPAPER, APP_COLOR_WALLPAPER_VIVID) + APP_COLOR_PRESETS.map { it.first }
    val colorNames =
        listOf(
            stringResource(R.string.app_color_default),
            stringResource(R.string.app_color_wallpaper),
            stringResource(R.string.app_color_wallpaper_vivid),
        ) + presetNames
    val color = indexPreferenceState(R.string.pref_key_app_color, defaultAppColor(context), colorValues)
    LemuroidSettingsMenuLink(
        title = { Text(text = stringResource(id = R.string.settings_title_theme)) },
        subtitle = {
            Text(text = "${themeNames.getOrElse(theme.value) { "" }} · ${colorNames.getOrElse(color.value) { "" }}")
        },
        onClick = { navController.navigateToRoute(MainRoute.SETTINGS_THEME) },
    )
}

/** Lemuroid-S: how games look and sound: filter (HD mode included), volume, FPS, orientation, position. */
@Composable
private fun VideoAndSoundSettings(navController: NavController) {
    LemuroidCardSettingsGroup(
        title = { Text(text = stringResource(id = R.string.settings_category_video_and_sound)) },
    ) {
        val filterNames = stringListResource(R.array.pref_key_shader_filter_display_names)
        val filter =
            indexPreferenceState(
                R.string.pref_key_shader_filter,
                SettingsManager.DEFAULT_SHADER_FILTER,
                stringListResource(R.array.pref_key_shader_filter_values).toList(),
            )
        // Lemuroid-S: the filter, HD mode quality and each system's filter are on one page.
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.display_filter)) },
            subtitle = { Text(text = filterNames.getOrElse(filter.value) { "" }) },
            onClick = { navController.navigateToRoute(MainRoute.SETTINGS_VIDEO_FILTER) },
        )
        // Lemuroid-S: the games' volume (the in-game menu's Volume changes the same setting).
        val volume =
            intPreferenceState(
                key = stringResource(id = R.string.pref_key_game_volume),
                default = SettingsManager.DEFAULT_GAME_VOLUME_STEPS,
            )
        LemuroidSettingsSlider(
            enabled = true,
            state = volume,
            steps = 9,
            valueRange = 0f..10f,
            title = { Text(text = stringResource(R.string.settings_title_volume)) },
            subtitle = {
                Text(text = stringResource(R.string.settings_description_fast_forward_volume, volume.value * 10))
            },
        )
        // Lemuroid-S: Off, FPS or Detailed; the choices come with a note on values devices hide.
        val framerateContext = LocalContext.current
        LemuroidSettingsList(
            state = rememberMemoryIntSettingState(remember { SettingsManager.framerateMode(framerateContext) }),
            title = { Text(text = stringResource(id = R.string.settings_title_show_framerate)) },
            items = framerateModeNames(),
            dialogHeader = { FramerateDialogHeader() },
            onItemSelected = { index, _ -> SettingsManager.setFramerateMode(framerateContext, index) },
        )
        LemuroidSettingsSwitch(
            state = booleanPreferenceState(R.string.pref_key_half_frame_rate, false),
            title = { Text(text = stringResource(id = R.string.settings_title_half_frame_rate)) },
            subtitle = { Text(text = stringResource(id = R.string.settings_description_half_frame_rate)) },
        )
        // Lemuroid-S: a TV doesn't rotate, and the game is centred filling its screen.
        if (rememberIsTV()) return@LemuroidCardSettingsGroup
        LemuroidSettingsList(
            state =
                indexPreferenceState(
                    R.string.pref_key_game_orientation,
                    OrientationSettings.SYSTEM,
                    stringListResource(R.array.pref_key_game_orientation_values),
                ),
            title = { Text(text = stringResource(id = R.string.settings_title_game_orientation)) },
            items = stringListResource(R.array.pref_key_game_orientation_display_names),
        )
        LemuroidSettingsList(
            state =
                indexPreferenceState(
                    R.string.pref_key_viewport_alignment,
                    "center",
                    stringListResource(R.array.pref_key_viewport_alignment_values).toList(),
                ),
            title = { Text(text = stringResource(id = R.string.settings_title_viewport_alignment)) },
            items = stringListResource(R.array.pref_key_viewport_alignment_display_names),
        )
    }
}

/**
 * Lemuroid-S: a folder's path as it is shown for Lemuroid-S/ROMS: "Games/ROMs" for a folder picked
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

/** Lemuroid-S: the games: rescanning, the ROMs folder, downloading cores and covers, Data saver. */
@Composable
private fun LibrarySettings(
    state: SettingsViewModel.State,
    indexingInProgress: Boolean,
    scanInProgress: Boolean,
    navController: NavController,
) {
    val context = LocalContext.current

    val currentDirectory = state.currentDirectory

    val currentDirectoryName =
        remember(state.currentDirectory) {
            runCatching {
                val uri = Uri.parse(currentDirectory)
                runCatching { folderPath(context, uri) }.getOrNull() ?: MainFolder.displayName(context, uri)
            }.getOrNull()
        }

    LemuroidCardSettingsGroup(title = { Text(text = stringResource(id = R.string.settings_category_library)) }) {
        if (scanInProgress) {
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.stop)) },
                onClick = { LibraryIndexScheduler.cancelLibrarySync(context) },
            )
        } else {
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.rescan)) },
                onClick = { LibraryIndexScheduler.scheduleLibrarySync(context) },
                enabled = !indexingInProgress,
            )
        }
        RomsFolderSettings(enabled = !indexingInProgress, currentCustomFolderName = currentDirectoryName)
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
}

/** Lemuroid-S: shown when "Autosave on exit" is turned on. */
@Composable
internal fun AutosaveWarningDialog(onDismiss: () -> Unit) {
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text(text = stringResource(id = R.string.settings_title_enable_autosave)) },
        text = { Text(text = stringResource(id = R.string.autosave_import_warning)) },
        confirmButton = {
            TextButton(onClick = onDismiss) { Text(text = stringResource(id = R.string.ok)) }
        },
    )
}

/** Lemuroid-S: opens the "Download resources" page. */
@Composable
private fun DownloadsSetting(navController: NavController) {
    LemuroidSettingsMenuLink(
        title = { Text(text = stringResource(id = R.string.downloads_title)) },
        subtitle = { Text(text = stringResource(id = R.string.downloads_description)) },
        onClick = { navController.navigateToRoute(MainRoute.SETTINGS_DOWNLOADS) },
    )
}
