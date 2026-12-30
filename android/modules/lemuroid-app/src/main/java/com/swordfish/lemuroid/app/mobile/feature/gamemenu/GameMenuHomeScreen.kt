package com.swordfish.lemuroid.app.mobile.feature.gamemenu

import android.content.Context
import android.content.Intent
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.VolumeUp
import androidx.compose.material.icons.filled.BatterySaver
import androidx.compose.material.icons.filled.Bolt
import androidx.compose.material.icons.filled.Code
import androidx.compose.material.icons.filled.PlayArrow
import androidx.compose.material.icons.filled.ScreenRotation
import androidx.compose.material.icons.filled.Sensors
import androidx.compose.material.icons.filled.SmartButton
import androidx.compose.material.icons.filled.Speed
import androidx.compose.material.icons.filled.SportsEsports
import androidx.compose.material.icons.filled.Timer
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Checkbox
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.SegmentedButton
import androidx.compose.material3.SegmentedButtonDefaults
import androidx.compose.material3.SingleChoiceSegmentedButtonRow
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.painter.Painter
import androidx.compose.ui.graphics.vector.rememberVectorPainter
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.unit.dp
import androidx.navigation.NavController
import com.alorma.compose.settings.storage.memory.rememberMemoryBooleanSettingState
import com.alorma.compose.settings.storage.memory.rememberMemoryIntSettingState
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.gamemenu.tilt.TiltConfigurationMenuEntry
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.WarningBox
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.rememberIsTV
import com.swordfish.lemuroid.app.shared.GameMenuContract
import com.swordfish.lemuroid.app.shared.cheats.CheatStore
import com.swordfish.lemuroid.app.shared.cheats.FbneoCheatSession
import com.swordfish.lemuroid.app.shared.cheats.FbneoCheats
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsList
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsSwitch
import com.swordfish.lemuroid.app.utils.android.settings.SlimSlider
import com.swordfish.lemuroid.app.utils.android.settings.booleanPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.indexPreferenceState
import com.swordfish.lemuroid.app.utils.android.stringListResource
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import com.swordfish.touchinput.radial.sensors.TiltConfiguration
import kotlin.math.roundToInt
import kotlin.reflect.KFunction1

@Composable
fun GameMenuHomeScreen(
    navController: NavController,
    gameMenuRequest: GameMenuActivity.GameMenuRequest,
    onResult: KFunction1<Intent.() -> Unit, Unit>,
    // NeoBandit: settings changed here are passed back when the menu closes; the menu stays open.
    onSetting: KFunction1<Intent.() -> Unit, Unit>,
) {
    Column(modifier = Modifier.verticalScroll(rememberScrollState())) {
        // NeoBandit: the order of every version's in-game menu: the game (resume, restart, close, states, disc,
        // cheats, fast-forward, screenshot), picture and sound, then the controls and the core's own settings.
        val context = LocalContext.current
        val isTV = rememberIsTV()
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.game_menu_resume)) },
            icon = {
                Icon(
                    imageVector = Icons.Filled.PlayArrow,
                    contentDescription = stringResource(id = R.string.game_menu_resume),
                )
            },
            onClick = { onResult { } },
        )

        var confirmRestart by remember { mutableStateOf(false) }
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.game_menu_restart)) },
            icon = {
                Icon(
                    painterResource(R.drawable.ic_menu_restart),
                    contentDescription = stringResource(id = R.string.game_menu_restart),
                )
            },
            onClick = { confirmRestart = true },
        )
        if (confirmRestart) {
            LosingProgressDialog(
                title = R.string.game_menu_restart,
                message = R.string.game_menu_restart_message,
                onDismiss = { confirmRestart = false },
                onConfirm = {
                    confirmRestart = false
                    onResult { putExtra(GameMenuContract.RESULT_RESET, true) }
                },
            )
        }

        // Asked only where closing loses what isn't saved.
        val keepsPlace = gameMenuRequest.coreConfig.statesSupported && remember { autosaves(context) }
        val quit = { onResult { putExtra(GameMenuContract.RESULT_QUIT, true) } }
        var confirmQuit by remember { mutableStateOf(false) }
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.game_menu_quit)) },
            icon = {
                Icon(
                    painterResource(R.drawable.ic_menu_quit),
                    contentDescription = stringResource(id = R.string.game_menu_quit),
                )
            },
            onClick = { if (keepsPlace) quit() else confirmQuit = true },
        )
        if (confirmQuit) {
            LosingProgressDialog(
                title = R.string.game_menu_quit,
                message = R.string.game_menu_quit_message,
                onDismiss = { confirmQuit = false },
                onConfirm = {
                    confirmQuit = false
                    quit()
                },
            )
        }

        if (gameMenuRequest.coreConfig.statesSupported) {
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.game_menu_save)) },
                icon = {
                    Icon(
                        painterResource(R.drawable.ic_menu_save),
                        contentDescription = stringResource(id = R.string.game_menu_save),
                    )
                },
                onClick = { navController.navigateToRoute(GameMenuRoute.SAVE) },
            )

            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.game_menu_load)) },
                icon = {
                    Icon(
                        painterResource(R.drawable.ic_menu_load),
                        contentDescription = stringResource(id = R.string.game_menu_load),
                    )
                },
                onClick = { navController.navigateToRoute(GameMenuRoute.LOAD) },
            )
        }

        if (gameMenuRequest.numDisks > 1) {
            LemuroidSettingsList(
                title = { Text(text = stringResource(id = R.string.game_menu_change_disk_button)) },
                items = (1..gameMenuRequest.numDisks).map { stringResource(R.string.game_menu_change_disk_disk, it) },
                useSelectedValueAsSubtitle = false,
                icon = {
                    Icon(
                        painterResource(R.drawable.ic_menu_disk),
                        contentDescription = stringResource(id = R.string.game_menu_change_disk_button),
                    )
                },
                state = rememberMemoryIntSettingState(gameMenuRequest.currentDisk),
                onItemSelected = { index, _ ->
                    onResult { putExtra(GameMenuContract.RESULT_CHANGE_DISK, index) }
                },
            )
        }

        val coreID = gameMenuRequest.coreConfig.coreID
        val showCheats = CheatStore.supports(coreID) || FbneoCheats.supports(coreID)
        // FBNeo games without a cheat file: the row stays, greyed, saying so.
        val noCheats = FbneoCheats.supports(coreID) && FbneoCheatSession.options().isEmpty()
        if (showCheats) {
            LemuroidSettingsMenuLink(
                enabled = !noCheats,
                title = { Text(text = stringResource(id = R.string.game_menu_cheats)) },
                subtitle = if (noCheats) ({ Text(text = stringResource(id = R.string.cheats_none_short)) }) else null,
                icon = {
                    Icon(
                        imageVector = Icons.Filled.Code,
                        contentDescription = stringResource(id = R.string.game_menu_cheats),
                    )
                },
                onClick = { navController.navigateToRoute(GameMenuRoute.CHEATS) },
            )
        }

        if (gameMenuRequest.fastForwardSupported) FastForwardItems(gameMenuRequest, onSetting)

        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.game_menu_screenshot)) },
            icon = {
                Icon(
                    painterResource(R.drawable.ic_menu_camera),
                    contentDescription = stringResource(id = R.string.game_menu_screenshot),
                )
            },
            onClick = { onResult { putExtra(GameMenuContract.RESULT_SCREENSHOT, true) } },
        )

        MenuGroupDivider()

        // NeoBandit: Video filter opens its own page (this console's filter or the general one, and
        // HD mode quality).
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.display_filter)) },
            icon = {
                Icon(
                    painterResource(R.drawable.ic_menu_image),
                    contentDescription = stringResource(id = R.string.display_filter),
                )
            },
            value = currentVideoFilterName(gameMenuRequest.game.systemId),
            onClick = { navController.navigateToRoute(GameMenuRoute.VIDEO_FILTER) },
        )

        // NeoBandit: Volume opens a dialog with the volume (the same setting as in Settings) and Mute.
        var showVolumeDialog by remember { mutableStateOf(false) }
        var audioEnabled by remember { mutableStateOf(gameMenuRequest.audioEnabled) }
        val volumeKey = stringResource(R.string.pref_key_game_volume)
        // Read again when the dialog closes.
        val volume =
            remember(showVolumeDialog) {
                SharedPreferencesHelper
                    .getSharedPreferences(context)
                    .getInt(volumeKey, SettingsManager.DEFAULT_GAME_VOLUME)
            }
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.settings_title_volume)) },
            icon = {
                Icon(
                    imageVector = Icons.AutoMirrored.Filled.VolumeUp,
                    contentDescription = stringResource(id = R.string.settings_title_volume),
                )
            },
            value =
                if (audioEnabled) {
                    stringResource(R.string.settings_description_fast_forward_volume, volume * 10)
                } else {
                    stringResource(R.string.game_menu_mute_audio)
                },
            onClick = { showVolumeDialog = true },
        )
        if (showVolumeDialog) {
            VolumeDialog(
                muted = !audioEnabled,
                onDismiss = { showVolumeDialog = false },
                onDone = { muted ->
                    audioEnabled = !muted
                    onSetting { putExtra(GameMenuContract.RESULT_ENABLE_AUDIO, !muted) }
                },
            )
        }

        // NeoBandit: TVs don't rotate and have no touch controls or tilt sensor.
        if (!isTV) OrientationItem(onSetting)

        // NeoBandit: FPS counter and 30 fps mode.
        // FPS overlay: Off, FPS or Detailed (the same setting as in Settings > Video and sound).
        FramerateModeItem(onSetting)

        // NeoBandit: 30 fps mode (the same setting as in Settings > Video and sound).
        val halfFrameRateKey = stringResource(id = R.string.pref_key_half_frame_rate)
        LemuroidSettingsSwitch(
            title = { Text(text = stringResource(id = R.string.settings_title_half_frame_rate)) },
            icon = {
                Icon(
                    imageVector = Icons.Filled.BatterySaver,
                    contentDescription = stringResource(id = R.string.settings_title_half_frame_rate),
                )
            },
            state =
                rememberMemoryBooleanSettingState(
                    remember {
                        SharedPreferencesHelper
                            .getSharedPreferences(
                                context,
                            ).getBoolean(halfFrameRateKey, false)
                    },
                ),
            onCheckedChange = { enabled ->
                SharedPreferencesHelper
                    .getSharedPreferences(context)
                    .edit()
                    .putBoolean(halfFrameRateKey, enabled)
                    .apply()
                onSetting { putExtra(GameMenuContract.RESULT_HALF_FRAME_RATE_CHANGED, true) }
            },
        )

        MenuGroupDivider()
        if (isTV) {
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.settings_title_gamepad_settings)) },
                icon = {
                    Icon(
                        imageVector = Icons.Filled.SportsEsports,
                        contentDescription = stringResource(id = R.string.settings_title_gamepad_settings),
                    )
                },
                onClick = { navController.navigateToRoute(GameMenuRoute.CONTROLLERS) },
            )
        } else {
            TouchControlsItems(gameMenuRequest, onResult, onSetting)
        }
        val showCoreSettings =
            gameMenuRequest.advancedCoreOptions.isNotEmpty() || gameMenuRequest.coreOptions.isNotEmpty()
        if (showCoreSettings) {
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.settings_title_core_settings)) },
                icon = {
                    Icon(
                        painterResource(R.drawable.ic_menu_settings),
                        contentDescription = stringResource(id = R.string.settings_title_core_settings),
                    )
                },
                onClick = { navController.navigateToRoute(GameMenuRoute.OPTIONS) },
            )
        }
    }
}

/** NeoBandit: a thin line between the menu's groups. */
@Composable
private fun MenuGroupDivider() {
    HorizontalDivider(modifier = Modifier.padding(vertical = 4.dp))
}

/** NeoBandit: the in-game Volume dialog: a volume slider and Mute. */
@Composable
private fun VolumeDialog(
    muted: Boolean,
    onDismiss: () -> Unit,
    onDone: (Boolean) -> Unit,
) {
    val context = LocalContext.current
    val preferences = remember { SharedPreferencesHelper.getSharedPreferences(context) }
    val key = stringResource(R.string.pref_key_game_volume)
    var volume by remember {
        mutableFloatStateOf(preferences.getInt(key, SettingsManager.DEFAULT_GAME_VOLUME).toFloat())
    }
    var mute by remember { mutableStateOf(muted) }
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text(text = stringResource(R.string.settings_title_volume)) },
        text = {
            Column {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    SlimSlider(
                        modifier = Modifier.weight(1f),
                        enabled = !mute,
                        value = volume,
                        onValueChange = { volume = it },
                        valueRange = 0f..10f,
                        steps = 9,
                    )
                    Text(
                        modifier = Modifier.width(56.dp).padding(start = 8.dp),
                        text =
                            stringResource(
                                R.string.settings_description_fast_forward_volume,
                                volume.roundToInt() * 10,
                            ),
                    )
                }
                Row(
                    modifier =
                        Modifier
                            .fillMaxWidth()
                            .toggleable(value = mute, role = Role.Checkbox) { mute = it },
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    Checkbox(checked = mute, onCheckedChange = null)
                    Text(
                        modifier = Modifier.padding(start = 8.dp),
                        text = stringResource(R.string.game_menu_mute_audio),
                    )
                }
            }
        },
        confirmButton = {
            TextButton(
                onClick = {
                    preferences.edit().putInt(key, volume.roundToInt()).apply()
                    onDismiss()
                    onDone(mute)
                },
            ) { Text(text = stringResource(R.string.ok)) }
        },
        dismissButton = {
            TextButton(onClick = onDismiss) { Text(text = stringResource(R.string.cancel)) }
        },
    )
}

/** NeoBandit: screen orientation for all games (phones); portrait/landscape work with auto-rotate locked. */
@Composable
private fun OrientationItem(onSetting: KFunction1<Intent.() -> Unit, Unit>) {
    val orientationContext = LocalContext.current
    val orientationKey = stringResource(id = R.string.pref_key_game_orientation)
    val orientationValues = stringListResource(R.array.pref_key_game_orientation_values)
    LemuroidSettingsList(
        title = { Text(text = stringResource(id = R.string.game_menu_orientation)) },
        items = stringListResource(R.array.pref_key_game_orientation_display_names),
        useSelectedValueAsSubtitle = false,
        icon = {
            Icon(
                imageVector = Icons.Filled.ScreenRotation,
                contentDescription = stringResource(id = R.string.game_menu_orientation),
            )
        },
        state = indexPreferenceState(orientationKey, orientationValues.first(), orientationValues),
        onItemSelected = { index, _ ->
            SharedPreferencesHelper
                .getSharedPreferences(orientationContext)
                .edit()
                .putString(orientationKey, orientationValues[index])
                .apply()
            onSetting { putExtra(GameMenuContract.RESULT_ORIENTATION_CHANGED, true) }
        },
    )
}

/** NeoBandit: fast-forward on/off and its speed (the same setting as in Settings), used whenever it is on. */
@Composable
private fun FastForwardItems(
    gameMenuRequest: GameMenuActivity.GameMenuRequest,
    onSetting: KFunction1<Intent.() -> Unit, Unit>,
) {
    LemuroidSettingsSwitch(
        title = { Text(text = stringResource(id = R.string.game_menu_fast_forward)) },
        icon = {
            Icon(
                painterResource(R.drawable.ic_menu_fast_forward),
                contentDescription = stringResource(id = R.string.game_menu_fast_forward),
            )
        },
        state = rememberMemoryBooleanSettingState(gameMenuRequest.fastForwardEnabled),
        onCheckedChange = { enabled ->
            onSetting { putExtra(GameMenuContract.RESULT_ENABLE_FAST_FORWARD, enabled) }
        },
    )

    val speedKey = stringResource(id = R.string.pref_key_fast_forward_speed)
    val speedValues = stringListResource(R.array.pref_key_fast_forward_speed_values)
    LemuroidSettingsList(
        title = { Text(text = stringResource(id = R.string.game_menu_fast_forward_speed)) },
        items = stringListResource(R.array.pref_key_fast_forward_speed_display_names),
        useSelectedValueAsSubtitle = false,
        icon = {
            Icon(
                imageVector = Icons.Filled.Speed,
                contentDescription = stringResource(id = R.string.game_menu_fast_forward_speed),
            )
        },
        state = indexPreferenceState(speedKey, SettingsManager.DEFAULT_FAST_FORWARD_SPEED, speedValues),
        // Saved by the list; the game picks the new speed up when the menu closes.
        onItemSelected = { _, _ -> },
    )
}

/** NeoBandit: the fast-forward and turbo buttons for this console, editing the touch controls and tilt (phones). */
@Composable
private fun TouchControlsItems(
    gameMenuRequest: GameMenuActivity.GameMenuRequest,
    onResult: KFunction1<Intent.() -> Unit, Unit>,
    onSetting: KFunction1<Intent.() -> Unit, Unit>,
) {
    val context = LocalContext.current
    val systemId = gameMenuRequest.game.systemId
    // The same per-console choices as Settings > Controls > Fast-forward and turbo touch buttons.
    if (gameMenuRequest.fastForwardSupported) {
        ButtonShownSwitch(
            title = R.string.settings_title_fast_forward_button,
            icon = rememberVectorPainter(Icons.Filled.SmartButton),
            shown = remember { SettingsManager.fastForwardButtonShown(context, systemId) },
            key = SettingsManager.fastForwardButtonSystemKey(context, systemId),
        ) { onSetting { putExtra(GameMenuContract.RESULT_FAST_FORWARD_BUTTON_CHANGED, true) } }
    }
    ButtonShownSwitch(
        title = R.string.settings_title_turbo_button,
        icon = rememberVectorPainter(Icons.Filled.Bolt),
        shown = remember { SettingsManager.turboButtonShown(context, systemId) },
        key = SettingsManager.turboButtonSystemKey(context, systemId),
    ) { onSetting { putExtra(GameMenuContract.RESULT_TURBO_BUTTON_CHANGED, true) } }

    LemuroidSettingsMenuLink(
        title = { Text(text = stringResource(id = R.string.game_menu_edit_touch_controls)) },
        icon = {
            Icon(
                painterResource(R.drawable.ic_menu_controls),
                contentDescription = stringResource(id = R.string.game_menu_edit_touch_controls),
            )
        },
        onClick = {
            onResult { putExtra(GameMenuContract.RESULT_EDIT_TOUCH_CONTROLS, true) }
        },
    )

    if (gameMenuRequest.allTiltConfigurations.isNotEmpty()) {
        val tiltConfigurationEntries =
            gameMenuRequest.allTiltConfigurations
                .map { TiltConfigurationMenuEntry.fromTiltConfiguration(it) }

        val selectedIndex =
            gameMenuRequest.allTiltConfigurations
                .indexOf(gameMenuRequest.currentTiltConfiguration)

        LemuroidSettingsList(
            title = { Text(text = stringResource(id = R.string.game_menu_tilt_sensor)) },
            items = tiltConfigurationEntries.map { stringResource(it.descriptionId) },
            useSelectedValueAsSubtitle = false,
            icon = {
                Icon(
                    imageVector = Icons.Default.Sensors,
                    contentDescription = stringResource(id = R.string.game_menu_tilt_sensor),
                )
            },
            state = rememberMemoryIntSettingState(selectedIndex),
            choiceFooter =
                if (gameMenuRequest.currentTiltConfiguration != TiltConfiguration.Disabled) {
                    { CenterTiltButton { onResult { putExtra(GameMenuContract.RESULT_CENTER_TILT, true) } } }
                } else {
                    null
                },
            onItemSelected = { index, _ ->
                onSetting {
                    putExtra(
                        GameMenuContract.RESULT_CHANGE_TILT_CONFIG,
                        tiltConfigurationEntries[index].configuration,
                    )
                }
            },
        )
    }
}

/** NeoBandit: measures the tilt's resting position again, from how the device is held when the game resumes. */
@Composable
private fun CenterTiltButton(onClick: () -> Unit) {
    Column(modifier = Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 12.dp)) {
        FilledTonalButton(onClick = onClick, modifier = Modifier.fillMaxWidth()) {
            Text(text = stringResource(id = R.string.game_menu_center_tilt))
        }
        Text(
            text = stringResource(id = R.string.game_menu_center_tilt_description),
            style = MaterialTheme.typography.bodySmall,
            color = MaterialTheme.colorScheme.onSurfaceVariant,
            modifier = Modifier.padding(top = 8.dp),
        )
    }
}

/** NeoBandit: shows or hides an on-screen button for this console (stored as that console's choice). */
@Composable
private fun ButtonShownSwitch(
    title: Int,
    icon: Painter,
    shown: Boolean,
    key: String,
    onChanged: () -> Unit,
) {
    val context = LocalContext.current
    LemuroidSettingsSwitch(
        title = { Text(text = stringResource(id = title)) },
        icon = { Icon(icon, contentDescription = stringResource(id = title)) },
        state = rememberMemoryBooleanSettingState(shown),
        onCheckedChange = { show ->
            SharedPreferencesHelper
                .getSharedPreferences(context)
                .edit()
                .putString(
                    key,
                    if (show) SettingsManager.FAST_FORWARD_BUTTON_SHOW else SettingsManager.FAST_FORWARD_BUTTON_HIDE,
                ).apply()
            onChanged()
        },
    )
}

/** NeoBandit: the FPS overlay: Off, FPS and speed, or Detailed (with a note on values devices hide). */
@Composable
private fun FramerateModeItem(onSetting: KFunction1<Intent.() -> Unit, Unit>) {
    val context = LocalContext.current
    LemuroidSettingsList(
        title = { Text(text = stringResource(id = R.string.settings_title_show_framerate)) },
        items = framerateModeNames(),
        useSelectedValueAsSubtitle = false,
        icon = {
            Icon(
                imageVector = Icons.Filled.Timer,
                contentDescription = stringResource(id = R.string.settings_title_show_framerate),
            )
        },
        state = rememberMemoryIntSettingState(remember { SettingsManager.framerateMode(context) }),
        dialogHeader = {
            FramerateDialogHeader {
                onSetting { putExtra(GameMenuContract.RESULT_SHOW_FRAMERATE_CHANGED, true) }
            }
        },
        onItemSelected = { index, _ ->
            SettingsManager.setFramerateMode(context, index)
            onSetting { putExtra(GameMenuContract.RESULT_SHOW_FRAMERATE_CHANGED, true) }
        },
    )
}

/**
 * NeoBandit: the top of the Show FPS choices: the note on values devices hide, and the overlay's
 * corner (top left or top right), changed right there.
 */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
internal fun FramerateDialogHeader(onPositionChanged: () -> Unit = {}) {
    val context = LocalContext.current
    var right by remember { mutableStateOf(SettingsManager.framerateRight(context)) }
    Column {
        Text(text = stringResource(R.string.framerate_detailed_note))
        Text(
            text = stringResource(R.string.framerate_position),
            style = MaterialTheme.typography.labelLarge,
            modifier = Modifier.padding(top = 12.dp, bottom = 6.dp),
        )
        SingleChoiceSegmentedButtonRow(modifier = Modifier.fillMaxWidth()) {
            listOf(false, true).forEachIndexed { index, isRight ->
                SegmentedButton(
                    selected = right == isRight,
                    onClick = {
                        if (right != isRight) {
                            right = isRight
                            SettingsManager.setFramerateRight(context, isRight)
                            onPositionChanged()
                        }
                    },
                    shape = SegmentedButtonDefaults.itemShape(index = index, count = 2),
                ) {
                    Text(
                        text =
                            stringResource(
                                if (isRight) R.string.framerate_position_right else R.string.framerate_position_left,
                            ),
                        maxLines = 1,
                    )
                }
            }
        }
    }
}

/** NeoBandit: Off, FPS, Detailed, in the order of SettingsManager.FRAMERATE_*. */
@Composable
internal fun framerateModeNames() =
    listOf(
        stringResource(com.swordfish.lemuroid.lib.R.string.value_disabled),
        stringResource(R.string.framerate_mode_fps),
        stringResource(R.string.framerate_mode_detailed),
    )

/** NeoBandit: before restarting or closing a game, which loses what isn't saved. */
@Composable
private fun LosingProgressDialog(
    title: Int,
    message: Int,
    onDismiss: () -> Unit,
    onConfirm: () -> Unit,
) {
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text(text = stringResource(title)) },
        text = { WarningBox(text = stringResource(message)) },
        confirmButton = {
            TextButton(onClick = onConfirm) { Text(text = stringResource(title)) }
        },
        dismissButton = {
            TextButton(onClick = onDismiss) { Text(text = stringResource(R.string.cancel)) }
        },
    )
}

/** Whether closing the game saves its place (Settings > Games > Autosave on exit). */
private fun autosaves(context: Context): Boolean =
    SharedPreferencesHelper
        .getSharedPreferences(context)
        .getBoolean(context.getString(R.string.pref_key_autosave), true)
