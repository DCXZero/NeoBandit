package com.swordfish.lemuroid.app.mobile.feature.settings.fastforward

import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Bolt
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.key
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.painter.Painter
import androidx.compose.ui.graphics.vector.rememberVectorPainter
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalResources
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import com.alorma.compose.settings.storage.base.SettingValueState
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.settings.ResetAllSystemsButton
import com.swordfish.lemuroid.app.mobile.feature.settings.SettingsManager
import com.swordfish.lemuroid.app.mobile.feature.settings.resetPreferencesWithPrefix
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidCardSettingsGroup
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsPage
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsSwitch
import com.swordfish.lemuroid.app.utils.android.settings.booleanPreferenceState
import com.swordfish.lemuroid.app.utils.android.settings.indexPreferenceState
import com.swordfish.lemuroid.app.utils.android.stringListResource
import com.swordfish.lemuroid.lib.library.GameSystem

/**
 * Lemuroid-S: Touch buttons: the on-screen fast-forward and turbo buttons for all consoles, then each
 * console's own choice, with one row per console holding both switches. A console follows the switches
 * on top until one of its own is changed; Reset all makes them all follow again.
 */
@Composable
fun TouchButtonsSettingsScreen(modifier: Modifier = Modifier) {
    val context = LocalContext.current
    val resources = LocalResources.current
    val systems = remember(resources) { GameSystem.all().sortedBy { resources.getString(it.titleResId) } }
    val values = stringListResource(R.array.pref_key_fast_forward_button_system_values)
    val fastForwardPrefix = stringResource(R.string.pref_key_fast_forward_button_system_prefix)
    val turboPrefix = stringResource(R.string.pref_key_turbo_button_system_prefix)
    var resetCount by remember { mutableIntStateOf(0) }

    val fastForwardAll = booleanPreferenceState(R.string.pref_key_fast_forward_button, true)
    val turboAll = booleanPreferenceState(R.string.pref_key_turbo_button, true)
    val fastForwardIcon = painterResource(R.drawable.ic_menu_fast_forward)
    val turboIcon = rememberVectorPainter(Icons.Filled.Bolt)
    val fastForwardName = stringResource(R.string.settings_title_fast_forward_button)
    val turboName = stringResource(R.string.settings_title_turbo_button)

    LemuroidSettingsPage(modifier = modifier.fillMaxSize()) {
        LemuroidCardSettingsGroup(title = { Text(text = stringResource(R.string.touch_buttons_all_systems)) }) {
            LemuroidSettingsSwitch(
                state = fastForwardAll,
                title = { Text(text = fastForwardName) },
                subtitle = { Text(text = stringResource(R.string.settings_description_fast_forward_button)) },
            )
            LemuroidSettingsSwitch(
                state = turboAll,
                title = { Text(text = turboName) },
                subtitle = { Text(text = stringResource(R.string.settings_description_turbo_button)) },
            )
        }
        LemuroidCardSettingsGroup(title = { Text(text = stringResource(R.string.touch_buttons_per_system)) }) {
            ResetAllSystemsButton(onReset = {
                resetPreferencesWithPrefix(context, fastForwardPrefix)
                resetPreferencesWithPrefix(context, turboPrefix)
                resetCount++
            })
            key(resetCount) {
                systems.forEach { system ->
                    val dbname = system.id.dbname
                    val fastForward =
                        indexPreferenceState(
                            SettingsManager.fastForwardButtonSystemKey(context, dbname),
                            SettingsManager.FAST_FORWARD_BUTTON_DEFAULT,
                            values,
                        )
                    val turbo =
                        indexPreferenceState(
                            SettingsManager.turboButtonSystemKey(context, dbname),
                            SettingsManager.FAST_FORWARD_BUTTON_DEFAULT,
                            values,
                        )
                    Row(
                        modifier = Modifier.fillMaxWidth().heightIn(min = 56.dp).padding(horizontal = 16.dp),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        Text(
                            text = stringResource(system.titleResId),
                            style = MaterialTheme.typography.bodyLarge,
                            maxLines = 2,
                            overflow = TextOverflow.Ellipsis,
                            modifier = Modifier.weight(1f),
                        )
                        // Consoles without fast-forward (e.g. 3DS) have its switch off and greyed out.
                        ButtonSwitch(
                            state = fastForward,
                            followed = fastForwardAll.value,
                            enabled = system.fastForwardSupport,
                            icon = fastForwardIcon,
                            name = fastForwardName,
                        )
                        ButtonSwitch(
                            state = turbo,
                            followed = turboAll.value,
                            enabled = true,
                            icon = turboIcon,
                            name = turboName,
                        )
                    }
                }
            }
        }
    }
}

/** One console's switch for a button: its own choice, or the all-consoles one while it has none. */
@Composable
private fun ButtonSwitch(
    state: SettingValueState<Int>,
    followed: Boolean,
    enabled: Boolean,
    icon: Painter,
    name: String,
) {
    val shown =
        when (state.value) {
            SHOW_INDEX -> true
            HIDE_INDEX -> false
            else -> followed
        }
    val iconTint = MaterialTheme.colorScheme.onSurfaceVariant
    Row(modifier = Modifier.padding(start = 12.dp), verticalAlignment = Alignment.CenterVertically) {
        Icon(
            icon,
            contentDescription = name,
            modifier = Modifier.padding(end = 4.dp).size(20.dp),
            tint = if (enabled) iconTint else iconTint.copy(alpha = 0.38f),
        )
        Switch(
            checked = enabled && shown,
            enabled = enabled,
            onCheckedChange = { state.value = if (it) SHOW_INDEX else HIDE_INDEX },
        )
    }
}

/** Positions in pref_key_fast_forward_button_system_values (default, show, hide). */
private const val SHOW_INDEX = 1
private const val HIDE_INDEX = 2
