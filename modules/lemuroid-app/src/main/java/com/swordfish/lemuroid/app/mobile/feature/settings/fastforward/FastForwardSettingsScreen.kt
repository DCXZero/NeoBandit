package com.swordfish.lemuroid.app.mobile.feature.settings.fastforward

import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidCardSettingsGroup
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsList
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsPage
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsSlider
import com.swordfish.lemuroid.app.utils.android.settings.indexPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.intPreferenceState
import com.swordfish.lemuroid.app.utils.android.stringListResource

/** Lemuroid-S: Settings > Controls > Fast-forward: its speed and its sound. */
@Composable
fun FastForwardSettingsScreen(modifier: Modifier = Modifier) {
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

    LemuroidSettingsPage(modifier = modifier.fillMaxSize()) {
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
}
