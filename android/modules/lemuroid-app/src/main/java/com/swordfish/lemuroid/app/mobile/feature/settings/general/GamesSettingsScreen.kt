package com.swordfish.lemuroid.app.mobile.feature.settings.general

import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.navigation.NavController
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.main.MainRoute
import com.swordfish.lemuroid.app.mobile.feature.main.navigateToRoute
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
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

/** NeoBandit: autosave, cloud saves, fast-forward and the cores' settings. */
@Composable
fun GamesSettingsScreen(
    modifier: Modifier = Modifier,
    isSaveSyncSupported: Boolean,
    navController: NavController,
) {
    LemuroidSettingsPage(modifier = modifier) {
        LemuroidCardSettingsGroup(
            title = { Text(text = stringResource(id = R.string.game_menu_state_autosave)) },
        ) {
            LemuroidSettingsSwitch(
                state = booleanPreferenceState(R.string.pref_key_autosave, true),
                title = { Text(text = stringResource(id = R.string.settings_title_enable_autosave)) },
                subtitle = { Text(text = stringResource(id = R.string.settings_description_enable_autosave)) },
            )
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
            if (isSaveSyncSupported) {
                LemuroidSettingsMenuLink(
                    title = { Text(text = stringResource(id = R.string.settings_title_save_sync)) },
                    subtitle = { Text(text = stringResource(id = R.string.settings_description_save_sync)) },
                    onClick = { navController.navigateToRoute(MainRoute.SETTINGS_SAVE_SYNC) },
                )
            }
        }
        FastForwardSettings()
        LemuroidCardSettingsGroup(
            title = { Text(text = stringResource(id = R.string.about_cores)) },
        ) {
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.settings_title_core_settings)) },
                subtitle = { Text(text = stringResource(id = R.string.settings_description_core_settings)) },
                onClick = { navController.navigateToRoute(MainRoute.SETTINGS_CORES) },
            )
        }
    }
}

/** NeoBandit: fast-forward's speed and its sound. */
@Composable
private fun FastForwardSettings() {
    val audioModeValues = stringListResource(R.array.pref_key_fast_forward_audio_values)
    val audioMode =
        indexPreferenceState(
            R.string.pref_key_fast_forward_audio,
            SettingsManager.DEFAULT_FAST_FORWARD_AUDIO,
            audioModeValues,
        )
    val volume =
        intPreferenceState(
            key = stringResource(id = R.string.pref_key_fast_forward_volume),
            default = SettingsManager.DEFAULT_FAST_FORWARD_VOLUME_STEPS,
        )
    val isLowerVolumeMode = audioModeValues.getOrNull(audioMode.value) == SettingsManager.FAST_FORWARD_AUDIO_LOWER

    LemuroidCardSettingsGroup(
        title = { Text(text = stringResource(id = R.string.settings_category_fast_forward)) },
    ) {
        LemuroidSettingsList(
            state =
                indexPreferenceState(
                    R.string.pref_key_fast_forward_speed,
                    SettingsManager.DEFAULT_FAST_FORWARD_SPEED,
                    stringListResource(R.array.pref_key_fast_forward_speed_values),
                ),
            title = { Text(text = stringResource(id = R.string.settings_title_fast_forward_speed)) },
            items = stringListResource(R.array.pref_key_fast_forward_speed_display_names),
        )
        LemuroidSettingsList(
            state = audioMode,
            title = { Text(text = stringResource(id = R.string.settings_title_fast_forward_audio)) },
            items = stringListResource(R.array.pref_key_fast_forward_audio_display_names),
        )
        if (isLowerVolumeMode) {
            LemuroidSettingsSlider(
                enabled = true,
                state = volume,
                steps = 9,
                valueRange = 0f..10f,
                title = { Text(text = stringResource(R.string.settings_title_fast_forward_volume)) },
                subtitle = {
                    Text(
                        text = stringResource(R.string.settings_description_fast_forward_volume, volume.value * 10),
                    )
                },
            )
        }
    }
}
