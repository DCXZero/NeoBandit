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
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsSwitch
import com.swordfish.lemuroid.app.utils.android.settings.booleanPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.indexPreferenceState
import com.swordfish.lemuroid.app.utils.android.stringListResource

/** NeoBandit: autosave, fast-forward and the cores' settings. */
@Composable
fun GamesSettingsScreen(
    modifier: Modifier = Modifier,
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
        }
        LemuroidCardSettingsGroup {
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
                    Text(
                        text = "${speedNames.getOrElse(
                            speed.value,
                        ) { "" }} · ${audioNames.getOrElse(audio.value) { "" }}",
                    )
                },
                onClick = { navController.navigateToRoute(MainRoute.SETTINGS_FAST_FORWARD) },
            )
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.settings_title_core_settings)) },
                subtitle = { Text(text = stringResource(id = R.string.settings_description_core_settings)) },
                onClick = { navController.navigateToRoute(MainRoute.SETTINGS_CORES) },
            )
        }
    }
}
