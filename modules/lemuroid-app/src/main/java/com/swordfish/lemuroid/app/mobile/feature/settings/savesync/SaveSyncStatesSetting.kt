package com.swordfish.lemuroid.app.mobile.feature.settings.savesync

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Checkbox
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.unit.dp
import com.alorma.compose.settings.storage.base.SettingValueState
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.WarningBox
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink

/**
 * NeoBandit: which cores' states are synced. [light] and [heavy] are apart (each core's name, and the
 * one shown): the light ones go on or off together, the heavy ones come with a warning.
 */
@Composable
fun SaveSyncStatesSetting(
    state: SettingValueState<Set<String>>,
    light: List<Pair<String, String>>,
    heavy: List<Pair<String, String>>,
    enabled: Boolean,
) {
    var showDialog by remember { mutableStateOf(false) }

    LemuroidSettingsMenuLink(
        enabled = enabled,
        title = { Text(text = stringResource(id = R.string.settings_save_sync_include_states)) },
        subtitle = { Text(text = stringResource(id = R.string.settings_save_sync_include_states_description)) },
        onClick = { showDialog = true },
    )

    if (!showDialog) return

    val lightNames = light.map { it.first }.toSet()
    val allLight = state.value.containsAll(lightNames)

    AlertDialog(
        title = { Text(text = stringResource(id = R.string.settings_save_sync_include_states)) },
        text = {
            Column(
                modifier = Modifier.verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(8.dp),
            ) {
                Text(text = stringResource(id = R.string.settings_save_sync_include_states_description))
                SectionTitle(stringResource(id = R.string.settings_save_sync_light_states))
                OutlinedButton(
                    onClick = { state.value = if (allLight) state.value - lightNames else state.value + lightNames },
                ) {
                    Text(
                        text =
                            stringResource(
                                id =
                                    if (allLight) {
                                        R.string.settings_save_sync_light_states_all_off
                                    } else {
                                        R.string.settings_save_sync_light_states_all_on
                                    },
                            ),
                    )
                }
                CoreChoices(state, light)
                SectionTitle(stringResource(id = R.string.settings_save_sync_heavy_states))
                WarningBox(text = stringResource(id = R.string.settings_save_sync_heavy_states_warning))
                CoreChoices(state, heavy)
            }
        },
        onDismissRequest = { showDialog = false },
        confirmButton = {
            TextButton(onClick = { showDialog = false }) { Text(text = stringResource(id = R.string.ok)) }
        },
    )
}

@Composable
private fun SectionTitle(text: String) {
    Text(
        text = text,
        style = MaterialTheme.typography.titleMedium,
        color = MaterialTheme.colorScheme.primary,
        modifier = Modifier.padding(top = 8.dp),
    )
}

@Composable
private fun CoreChoices(
    state: SettingValueState<Set<String>>,
    cores: List<Pair<String, String>>,
) {
    Column {
        cores.forEach { (name, visibleName) ->
            val isSelected = name in state.value
            Row(
                modifier =
                    Modifier
                        .fillMaxWidth()
                        .heightIn(min = 56.dp)
                        .toggleable(
                            role = Role.Checkbox,
                            value = isSelected,
                            onValueChange = { on -> state.value = if (on) state.value + name else state.value - name },
                        ),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Text(
                    text = visibleName,
                    style = MaterialTheme.typography.bodyMedium,
                    modifier = Modifier.weight(1f),
                )
                Checkbox(checked = isSelected, onCheckedChange = null)
            }
        }
    }
}
