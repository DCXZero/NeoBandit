package com.swordfish.lemuroid.app.mobile.feature.settings.general

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.navigation.NavController
import com.alorma.compose.settings.storage.memory.rememberMemoryIntSettingState
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.gamemenu.FramerateDialogHeader
import com.swordfish.lemuroid.app.mobile.feature.gamemenu.framerateModeNames
import com.swordfish.lemuroid.app.mobile.feature.main.MainRoute
import com.swordfish.lemuroid.app.mobile.feature.main.navigateToRoute
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.CautionBox
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.WarningBox
import com.swordfish.lemuroid.app.shared.game.GraphicsApi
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
import com.swordfish.lemuroid.lib.core.CoreVariablesManager
import com.swordfish.lemuroid.lib.R as SharedR

/** NeoBandit: how games look and sound: filter (HD mode included), orientation, position, FPS, volume. */
@Composable
fun VideoAndSoundSettingsScreen(
    modifier: Modifier = Modifier,
    navController: NavController,
) {
    LemuroidSettingsPage(modifier = modifier) {
        LemuroidCardSettingsGroup(
            title = { Text(text = stringResource(id = R.string.settings_category_picture)) },
        ) {
            val filterNames = stringListResource(R.array.pref_key_shader_filter_display_names)
            val filter =
                indexPreferenceState(
                    R.string.pref_key_shader_filter,
                    SettingsManager.DEFAULT_SHADER_FILTER,
                    stringListResource(R.array.pref_key_shader_filter_values).toList(),
                )
            // NeoBandit: the filter, HD mode quality and each system's filter are on one page.
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.display_filter)) },
                subtitle = { Text(text = filterNames.getOrElse(filter.value) { "" }) },
                onClick = { navController.navigateToRoute(MainRoute.SETTINGS_VIDEO_FILTER) },
            )
            LemuroidSettingsList(
                state = resolutionState(),
                title = { Text(text = stringResource(id = SharedR.string.setting_ppsspp_internal_resolution)) },
                items = resolutionNames(),
                dialogHeader = {
                    Text(text = stringResource(id = SharedR.string.setting_note_internal_resolution))
                },
            )
            ResolutionWarnings(SETTINGS_BOX_PADDING)
            LemuroidSettingsSwitch(
                state = booleanPreferenceState(R.string.pref_key_enable_immersive_mode, false),
                title = { Text(text = stringResource(id = R.string.settings_title_immersive_mode)) },
                subtitle = { Text(text = stringResource(id = R.string.settings_description_immersive_mode)) },
            )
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
        LemuroidCardSettingsGroup(
            title = { Text(text = stringResource(id = R.string.settings_category_frame_rate)) },
        ) {
            // NeoBandit: Off, FPS or Detailed; the choices come with a note on values devices hide.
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
        }
        LemuroidCardSettingsGroup(
            title = { Text(text = stringResource(id = R.string.settings_category_graphics)) },
        ) {
            LemuroidSettingsList(
                state = indexPreferenceState(R.string.pref_key_graphics_api, GraphicsApi.AUTOMATIC, GraphicsApi.ALL),
                title = { Text(text = stringResource(id = R.string.settings_title_graphics_api)) },
                items = graphicsApiNames(),
            )
            ReopenNotice(SETTINGS_BOX_PADDING)
        }
        LemuroidCardSettingsGroup(
            title = { Text(text = stringResource(id = R.string.settings_category_sound)) },
        ) {
            // NeoBandit: the games' volume (the in-game menu's Volume changes the same setting).
            val volume =
                intPreferenceState(
                    key = stringResource(id = R.string.pref_key_game_volume),
                    default = SettingsManager.DEFAULT_GAME_VOLUME,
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
            LemuroidSettingsSwitch(
                state = booleanPreferenceState(R.string.pref_key_low_latency_audio, false),
                title = { Text(text = stringResource(id = R.string.settings_title_low_latency_audio)) },
                subtitle = { Text(text = stringResource(id = R.string.settings_description_low_latency_audio)) },
            )
        }
    }
}

/** NeoBandit: the internal resolution for all systems, by its place in [resolutionNames]. */
@Composable
fun resolutionState() =
    indexPreferenceState(
        CoreVariablesManager.RESOLUTION,
        CoreVariablesManager.RESOLUTIONS.first(),
        CoreVariablesManager.RESOLUTIONS,
    )

@Composable
fun resolutionNames() =
    listOf(stringResource(SharedR.string.value_resolution_native)) + CoreVariablesManager.RESOLUTIONS.drop(1)

/** Under its setting, as on the desktop: seen without opening the choices. */
@Composable
fun ResolutionWarnings(modifier: Modifier = Modifier) {
    Column(modifier = modifier, verticalArrangement = Arrangement.spacedBy(8.dp)) {
        WarningBox(text = stringResource(id = SharedR.string.setting_description_internal_resolution))
        ReopenNotice()
    }
}

/** NeoBandit: a running game keeps the old choice until it's opened again. */
@Composable
fun ReopenNotice(modifier: Modifier = Modifier) {
    CautionBox(text = stringResource(id = R.string.core_settings_applies_after_reopening), modifier = modifier)
}

/** Around a warning box under a setting's row. */
val SETTINGS_BOX_PADDING = Modifier.padding(start = 16.dp, end = 16.dp, top = 4.dp, bottom = 8.dp)

/** NeoBandit: in the order of [GraphicsApi.ALL]. */
@Composable
fun graphicsApiNames() = listOf(stringResource(R.string.graphics_api_automatic), "Vulkan", "OpenGL")
