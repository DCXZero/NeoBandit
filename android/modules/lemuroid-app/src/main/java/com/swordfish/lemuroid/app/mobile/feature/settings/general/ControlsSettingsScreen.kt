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
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.rememberIsTV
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

/**
 * NeoBandit: controllers and rumble, then on phones the touch controls: vibration, the fast-forward and
 * turbo buttons, and tilt.
 */
@Composable
fun ControlsSettingsScreen(
    modifier: Modifier = Modifier,
    navController: NavController,
) {
    val isTV = rememberIsTV()
    LemuroidSettingsPage(modifier = modifier) {
        LemuroidCardSettingsGroup(
            title = { Text(text = stringResource(id = R.string.settings_category_general)) },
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
        }
        // TVs have no touch controls.
        if (!isTV) {
            LemuroidCardSettingsGroup(
                title = { Text(text = stringResource(id = R.string.settings_category_touch_controls)) },
            ) {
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
}
