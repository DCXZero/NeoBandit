package com.swordfish.lemuroid.app.mobile.feature.gamemenu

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
import androidx.compose.material.icons.filled.BatterySaver
import androidx.compose.material.icons.filled.Bolt
import androidx.compose.material.icons.filled.Code
import androidx.compose.material.icons.filled.HighQuality
import androidx.compose.material.icons.filled.ScreenRotation
import androidx.compose.material.icons.filled.Sensors
import androidx.compose.material.icons.filled.Speed
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Checkbox
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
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
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.rememberIsTV
import com.swordfish.lemuroid.app.shared.GameMenuContract
import com.swordfish.lemuroid.app.shared.cheats.CheatStore
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsList
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsSwitch
import com.swordfish.lemuroid.app.utils.android.settings.SlimSlider
import com.swordfish.lemuroid.app.utils.android.settings.booleanPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.indexPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.intPreferenceState
import com.swordfish.lemuroid.app.utils.android.stringListResource
import com.swordfish.lemuroid.lib.preferences.SharedPreferencesHelper
import kotlin.math.roundToInt
import kotlin.reflect.KFunction1

@Composable
fun GameMenuHomeScreen(
    navController: NavController,
    gameMenuRequest: GameMenuActivity.GameMenuRequest,
    onResult: KFunction1<Intent.() -> Unit, Unit>,
    // Lemuroid-S: settings changed here are passed back when the menu closes; the menu stays open.
    onSetting: KFunction1<Intent.() -> Unit, Unit>,
) {
    Column(modifier = Modifier.verticalScroll(rememberScrollState())) {
        // Lemuroid-S: grouped as the game (save, load, disk, restart, quit), sound and picture,
        // fast-forward and the touch controls, then cheats and the core's own settings.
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

        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.game_menu_restart)) },
            icon = {
                Icon(
                    painterResource(R.drawable.ic_menu_restart),
                    contentDescription = stringResource(id = R.string.game_menu_restart),
                )
            },
            onClick = {
                onResult { putExtra(GameMenuContract.RESULT_RESET, true) }
            },
        )

        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.game_menu_quit)) },
            icon = {
                Icon(
                    painterResource(R.drawable.ic_menu_quit),
                    contentDescription = stringResource(id = R.string.game_menu_quit),
                )
            },
            onClick = {
                onResult { putExtra(GameMenuContract.RESULT_QUIT, true) }
            },
        )

        MenuGroupDivider()

        MenuGroupDivider()

        // Lemuroid-S: Volume opens a dialog with the volume (the same setting as in Settings) and Mute.
        var showVolumeDialog by remember { mutableStateOf(false) }
        var audioEnabled by remember { mutableStateOf(gameMenuRequest.audioEnabled) }
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.settings_title_volume)) },
            icon = {
                Icon(
                    painterResource(R.drawable.ic_menu_mute),
                    contentDescription = stringResource(id = R.string.settings_title_volume),
                )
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

        // Lemuroid-S: Video filter opens its own page (this console's filter or the general one).
        val filterContext = LocalContext.current
        val filterValues = stringListResource(R.array.pref_key_shader_filter_values)
        val globalFilterState =
            indexPreferenceState(R.string.pref_key_shader_filter, SettingsManager.DEFAULT_SHADER_FILTER, filterValues)
        val systemFilterKey = SettingsManager.screenFilterSystemKey(filterContext, gameMenuRequest.game.systemId)
        val systemFilterState =
            indexPreferenceState(
                systemFilterKey,
                SettingsManager.SYSTEM_DEFAULT,
                listOf(SettingsManager.SYSTEM_DEFAULT) + filterValues,
            )
        val effectiveFilter =
            if (systemFilterState.value > 0) {
                filterValues.getOrNull(systemFilterState.value - 1)
            } else {
                filterValues.getOrNull(globalFilterState.value)
            }
        val hdQualityKey = stringResource(id = R.string.pref_key_hd_mode_quality)
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(id = R.string.display_filter)) },
            icon = {
                Icon(
                    painterResource(R.drawable.ic_menu_image),
                    contentDescription = stringResource(id = R.string.display_filter),
                )
            },
            onClick = { navController.navigateToRoute(GameMenuRoute.VIDEO_FILTER) },
        )

        // HD mode quality (same setting as in Settings), usable while HD mode is the filter; its
        // choices open as a page like the other settings.
        LemuroidSettingsList(
            enabled = effectiveFilter == SettingsManager.HD_FILTER,
            state = intPreferenceState(hdQualityKey, SettingsManager.DEFAULT_HD_MODE_QUALITY),
            title = { Text(text = stringResource(R.string.settings_title_hd_quality)) },
            items =
                listOf(
                    stringResource(R.string.settings_hd_quality_low),
                    stringResource(R.string.settings_hd_quality_mid),
                    stringResource(R.string.settings_hd_quality_high),
                ),
            useSelectedValueAsSubtitle = false,
            icon = {
                Icon(
                    imageVector = Icons.Filled.HighQuality,
                    contentDescription = stringResource(R.string.settings_title_hd_quality),
                )
            },
            onItemSelected = { _, _ -> onSetting { putExtra(GameMenuContract.RESULT_SHADER_CHANGED, true) } },
        )

        // Lemuroid-S: FPS counter and 30 fps mode, with the display options after HD quality.
        val frameRateContext = LocalContext.current
        // FPS counter (the same setting as in Settings > Display).
        val showFramerateKey = stringResource(id = R.string.pref_key_show_framerate)
        LemuroidSettingsSwitch(
            title = { Text(text = stringResource(id = R.string.settings_title_show_framerate)) },
            icon = {
                Icon(
                    imageVector = Icons.Filled.Speed,
                    contentDescription = stringResource(id = R.string.settings_title_show_framerate),
                )
            },
            state =
                rememberMemoryBooleanSettingState(
                    remember {
                        SharedPreferencesHelper
                            .getSharedPreferences(
                                frameRateContext,
                            ).getBoolean(showFramerateKey, false)
                    },
                ),
            onCheckedChange = { enabled ->
                SharedPreferencesHelper
                    .getSharedPreferences(frameRateContext)
                    .edit()
                    .putBoolean(showFramerateKey, enabled)
                    .apply()
                onSetting { putExtra(GameMenuContract.RESULT_SHOW_FRAMERATE_CHANGED, true) }
            },
        )

        // Lemuroid-S: 30 fps mode (the same setting as in Settings > Display).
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
                                frameRateContext,
                            ).getBoolean(halfFrameRateKey, false)
                    },
                ),
            onCheckedChange = { enabled ->
                SharedPreferencesHelper
                    .getSharedPreferences(frameRateContext)
                    .edit()
                    .putBoolean(halfFrameRateKey, enabled)
                    .apply()
                onSetting { putExtra(GameMenuContract.RESULT_HALF_FRAME_RATE_CHANGED, true) }
            },
        )

        // Lemuroid-S: TVs don't rotate and have no touch controls or tilt sensor.
        val isTV = rememberIsTV()
        if (!isTV) OrientationItem(onSetting)

        // Lemuroid-S: fast-forward, then the touch controls (phones): the on-screen fast-forward and turbo
        // buttons for this console, editing the controls, tilt.
        if (gameMenuRequest.fastForwardSupported || !isTV) MenuGroupDivider()
        if (gameMenuRequest.fastForwardSupported) FastForwardItem(gameMenuRequest, onSetting)
        if (!isTV) TouchControlsItems(gameMenuRequest, onResult, onSetting)

        // Lemuroid-S: the last group: cheats (for cores that apply them), then the core's settings.
        val showCheats = CheatStore.supports(gameMenuRequest.coreConfig.coreID)
        val showCoreSettings =
            gameMenuRequest.advancedCoreOptions.isNotEmpty() || gameMenuRequest.coreOptions.isNotEmpty()
        if (showCheats || showCoreSettings) MenuGroupDivider()
        if (showCheats) {
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.game_menu_cheats)) },
                icon = {
                    Icon(
                        imageVector = Icons.Filled.Code,
                        contentDescription = stringResource(id = R.string.game_menu_cheats),
                    )
                },
                onClick = { navController.navigateToRoute(GameMenuRoute.CHEATS) },
            )
        }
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

/** Lemuroid-S: a thin line between the menu's groups. */
@Composable
private fun MenuGroupDivider() {
    HorizontalDivider(modifier = Modifier.padding(vertical = 4.dp))
}

/** Lemuroid-S: the in-game Volume dialog: a volume slider and Mute. */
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
        mutableFloatStateOf(preferences.getInt(key, SettingsManager.DEFAULT_GAME_VOLUME_STEPS).toFloat())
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

/** Lemuroid-S: screen orientation for all games (phones); portrait/landscape work with auto-rotate locked. */
@Composable
private fun OrientationItem(onSetting: KFunction1<Intent.() -> Unit, Unit>) {
    val orientationContext = LocalContext.current
    val orientationKey = stringResource(id = R.string.pref_key_game_orientation)
    val orientationValues = stringListResource(R.array.pref_key_game_orientation_values)
    LemuroidSettingsList(
        title = { Text(text = stringResource(id = R.string.game_menu_orientation)) },
        items = stringListResource(R.array.pref_key_game_orientation_display_names),
        // Lemuroid-S: no value under/next to the title, which doesn't fit the one-line menu row.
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

/**
 * Lemuroid-S: Fast forward as one list: Off or a speed. Picking a speed saves it as the default (same
 * setting as in Settings) and turns fast-forward on at that speed.
 */
@Composable
private fun FastForwardItem(
    gameMenuRequest: GameMenuActivity.GameMenuRequest,
    onSetting: KFunction1<Intent.() -> Unit, Unit>,
) {
    val context = LocalContext.current
    val speedKey = stringResource(id = R.string.pref_key_fast_forward_speed)
    val speedValues = stringListResource(R.array.pref_key_fast_forward_speed_values)
    val speedState = indexPreferenceState(speedKey, SettingsManager.DEFAULT_FAST_FORWARD_SPEED, speedValues)
    val state =
        rememberMemoryIntSettingState(
            if (gameMenuRequest.fastForwardEnabled) speedState.value + 1 else 0,
        )
    LemuroidSettingsList(
        title = { Text(text = stringResource(id = R.string.game_menu_fast_forward)) },
        items =
            listOf(stringResource(com.swordfish.lemuroid.lib.R.string.value_disabled)) +
                stringListResource(R.array.pref_key_fast_forward_speed_display_names),
        useSelectedValueAsSubtitle = false,
        icon = {
            Icon(
                painterResource(R.drawable.ic_menu_fast_forward),
                contentDescription = stringResource(id = R.string.game_menu_fast_forward),
            )
        },
        state = state,
        onItemSelected = { index, _ ->
            if (index > 0) {
                SharedPreferencesHelper
                    .getSharedPreferences(context)
                    .edit()
                    .putString(speedKey, speedValues[index - 1])
                    .apply()
            }
            onSetting { putExtra(GameMenuContract.RESULT_ENABLE_FAST_FORWARD, index > 0) }
        },
    )
}

/** Lemuroid-S: the on-screen fast-forward and turbo buttons for this console, editing the controls, tilt. */
@Composable
private fun TouchControlsItems(
    gameMenuRequest: GameMenuActivity.GameMenuRequest,
    onResult: KFunction1<Intent.() -> Unit, Unit>,
    onSetting: KFunction1<Intent.() -> Unit, Unit>,
) {
    val context = LocalContext.current
    val systemId = gameMenuRequest.game.systemId
    if (gameMenuRequest.fastForwardSupported) {
        // The same per-console choice as Settings > Touch controls > Fast-forward button per system.
        ButtonShownSwitch(
            title = R.string.settings_title_fast_forward_button,
            icon = painterResource(R.drawable.ic_menu_fast_forward),
            shown = remember { SettingsManager.fastForwardButtonShown(context, systemId) },
            key = SettingsManager.fastForwardButtonSystemKey(context, systemId),
        ) { onSetting { putExtra(GameMenuContract.RESULT_FAST_FORWARD_BUTTON_CHANGED, true) } }
    }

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

    // The same per-console choice as Settings > Touch controls > Turbo button per system.
    ButtonShownSwitch(
        title = R.string.settings_title_turbo_button,
        icon = rememberVectorPainter(Icons.Filled.Bolt),
        shown = remember { SettingsManager.turboButtonShown(context, systemId) },
        key = SettingsManager.turboButtonSystemKey(context, systemId),
    ) { onSetting { putExtra(GameMenuContract.RESULT_TURBO_BUTTON_CHANGED, true) } }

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

/** Lemuroid-S: shows or hides an on-screen button for this console (stored as that console's choice). */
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
