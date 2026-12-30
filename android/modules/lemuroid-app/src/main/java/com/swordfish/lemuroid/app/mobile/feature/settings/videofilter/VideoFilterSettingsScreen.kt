package com.swordfish.lemuroid.app.mobile.feature.settings.videofilter

import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.key
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalResources
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.settings.ResetAllSystemsButton
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.mobile.feature.settings.resetPreferencesWithPrefix
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.CautionBox
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidCardSettingsGroup
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsList
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsPage
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsSlider
import com.swordfish.lemuroid.app.utils.android.settings.SettingsRadioRows
import com.swordfish.lemuroid.app.utils.android.settings.indexPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.intPreferenceState
import com.swordfish.lemuroid.app.utils.android.stringListResource
import com.swordfish.lemuroid.lib.library.GameSystem

/**
 * NeoBandit: "Video filter": the general filter, HD mode quality and the warning, then each system,
 * which uses the general filter ("Default") or its own. Games apply it when they start; the in-game
 * menu changes this system's own choice when it has one.
 */
@Composable
fun VideoFilterSettingsScreen(modifier: Modifier = Modifier) {
    val context = LocalContext.current
    val resources = LocalResources.current

    val filterValues = stringListResource(R.array.pref_key_shader_filter_values)
    val filterNames = stringListResource(R.array.pref_key_shader_filter_display_names)
    val globalState =
        indexPreferenceState(R.string.pref_key_shader_filter, SettingsManager.DEFAULT_SHADER_FILTER, filterValues)
    val globalName = filterNames.getOrElse(globalState.value) { filterNames.first() }

    val systemValues = listOf(SettingsManager.SYSTEM_DEFAULT) + filterValues
    val systemNames = listOf(stringResource(R.string.artwork_type_names_default, globalName)) + filterNames

    val systems = remember(resources) { GameSystem.all().sortedBy { resources.getString(it.titleResId) } }
    var resetCount by remember { mutableIntStateOf(0) }

    val resetPrefix = stringResource(R.string.pref_key_shader_filter_system_prefix)

    val systemStates =
        key(resetCount) {
            systems.map {
                indexPreferenceState(
                    SettingsManager.screenFilterSystemKey(context, it.id.dbname),
                    SettingsManager.SYSTEM_DEFAULT,
                    systemValues,
                )
            }
        }
    val usesHd =
        filterValues.getOrNull(globalState.value) == SettingsManager.HD_FILTER ||
            systemStates.any { systemValues.getOrNull(it.value) == SettingsManager.HD_FILTER }

    LemuroidSettingsPage(modifier = modifier.fillMaxSize()) {
        LemuroidCardSettingsGroup(title = { Text(text = stringResource(id = R.string.display_filter)) }) {
            SettingsRadioRows(state = globalState, items = filterNames)
        }
        LemuroidCardSettingsGroup(title = { Text(text = stringResource(id = R.string.hd_mode_title)) }) {
            // Used (and can be changed) while HD mode is the filter of all systems, or of any.
            LemuroidSettingsSlider(
                enabled = usesHd,
                state =
                    intPreferenceState(
                        key = stringResource(id = R.string.pref_key_hd_mode_quality),
                        default = SettingsManager.DEFAULT_HD_MODE_QUALITY,
                    ),
                steps = 1,
                valueRange = 0f..2f,
                title = { Text(text = stringResource(R.string.settings_title_hd_quality)) },
                valueLabels =
                    listOf(
                        stringResource(R.string.settings_hd_quality_low),
                        stringResource(R.string.settings_hd_quality_mid),
                        stringResource(R.string.settings_hd_quality_high),
                    ),
            )
        }
        // NeoBandit: filters cost speed on every frame; heavy ones slow weak TVs and phones down.
        CautionBox(
            text = stringResource(R.string.video_filter_warning),
            modifier = Modifier.padding(horizontal = 16.dp),
        )
        LemuroidCardSettingsGroup(
            title = { Text(text = stringResource(id = R.string.settings_title_video_filter_per_system)) },
        ) {
            ResetAllSystemsButton(onReset = {
                resetPreferencesWithPrefix(context, resetPrefix)
                resetCount++
            })
            systems.forEachIndexed { index, system ->
                LemuroidSettingsList(
                    state = systemStates[index],
                    title = { Text(text = stringResource(id = system.titleResId)) },
                    items = systemNames,
                )
            }
        }
    }
}
