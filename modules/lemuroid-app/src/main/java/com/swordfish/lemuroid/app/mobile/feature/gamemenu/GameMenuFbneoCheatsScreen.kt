package com.swordfish.lemuroid.app.mobile.feature.gamemenu

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.RadioButton
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.WarningBox
import com.swordfish.lemuroid.app.shared.cheats.FbneoCheatSession
import com.swordfish.lemuroid.app.shared.cheats.FbneoCheats

/**
 * Lemuroid-S: the in-game Cheats page for FBNeo games: the cheats of the game's FBNeo cheat file. An
 * on/off cheat is a switch; one with several values (a stage, a number of lives...) opens a list.
 * Changes apply when the menu closes and stay until the game is closed.
 */
@Composable
fun GameMenuFbneoCheatsScreen(onCheatsChanged: () -> Unit) {
    val options = remember { FbneoCheatSession.options() }
    // Bumped on each change, so rows read their value again.
    var version by remember { mutableIntStateOf(0) }
    var choosing by remember { mutableStateOf<FbneoCheats.Option?>(null) }

    val setValue = { option: FbneoCheats.Option, value: String ->
        FbneoCheatSession.setValue(option, value)
        version++
        onCheatsChanged()
    }

    LazyColumn(modifier = Modifier.fillMaxSize()) {
        item { WarningBox(text = stringResource(R.string.cheats_warning), modifier = Modifier.padding(16.dp)) }
        items(options, key = { it.key }) { option ->
            val value = remember(version) { FbneoCheatSession.value(option) }
            val on = value != option.values.first()
            Row(
                modifier =
                    Modifier
                        .fillMaxWidth()
                        .heightIn(min = 56.dp)
                        .clickable(role = if (option.isSwitch) Role.Switch else Role.Button) {
                            if (option.isSwitch) {
                                setValue(option, if (on) option.values[0] else option.values[1])
                            } else {
                                choosing = option
                            }
                        }.padding(horizontal = 16.dp, vertical = 6.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Column(modifier = Modifier.weight(1f)) {
                    Text(
                        text = option.name,
                        style = MaterialTheme.typography.bodyLarge,
                        maxLines = 2,
                        overflow = TextOverflow.Ellipsis,
                    )
                    if (!option.isSwitch) {
                        Text(
                            text = option.label(value),
                            style = MaterialTheme.typography.bodySmall,
                            color =
                                if (on) {
                                    MaterialTheme.colorScheme.primary
                                } else {
                                    MaterialTheme.colorScheme.onSurfaceVariant
                                },
                            maxLines = 1,
                            overflow = TextOverflow.Ellipsis,
                        )
                    }
                }
                if (option.isSwitch) {
                    Switch(checked = on, onCheckedChange = null, modifier = Modifier.padding(start = 8.dp))
                }
            }
        }
    }

    choosing?.let { option ->
        val current = remember(option, version) { FbneoCheatSession.value(option) }
        AlertDialog(
            onDismissRequest = { choosing = null },
            title = { Text(text = option.name) },
            text = {
                Column(modifier = Modifier.verticalScroll(rememberScrollState())) {
                    option.values.forEach { value ->
                        Row(
                            modifier =
                                Modifier
                                    .fillMaxWidth()
                                    .heightIn(min = 48.dp)
                                    .selectable(
                                        selected = value == current,
                                        role = Role.RadioButton,
                                        onClick = {
                                            setValue(option, value)
                                            choosing = null
                                        },
                                    ),
                            verticalAlignment = Alignment.CenterVertically,
                        ) {
                            RadioButton(selected = value == current, onClick = null)
                            Text(
                                text = option.label(value),
                                style = MaterialTheme.typography.bodyLarge,
                                modifier = Modifier.padding(start = 12.dp),
                            )
                        }
                    }
                }
            },
            confirmButton = {
                TextButton(onClick = { choosing = null }) { Text(text = stringResource(R.string.cancel)) }
            },
        )
    }
}
