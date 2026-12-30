package com.swordfish.lemuroid.app.mobile.feature.settings.general

import android.content.Context
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.main.FirstLaunchSetup
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.WarningBox
import com.swordfish.lemuroid.app.tv.setup.TVSetupActivity
import com.swordfish.lemuroid.app.tv.shared.TVHelper
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidCardSettingsGroup
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsPage

/** NeoBandit: the setup again, and the factory reset. */
@Composable
fun AdvancedSettingsScreen(
    modifier: Modifier = Modifier,
    onReset: () -> Unit,
) {
    val context = LocalContext.current
    var asked by rememberSaveable { mutableStateOf(false) }
    LemuroidSettingsPage(modifier = modifier) {
        LemuroidCardSettingsGroup {
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(id = R.string.settings_title_first_launch_setup)) },
                subtitle = { Text(text = stringResource(id = R.string.settings_description_first_launch_setup)) },
                onClick = { rerunFirstLaunchSetup(context) },
            )
        }
        LemuroidCardSettingsGroup {
            LemuroidSettingsMenuLink(
                title = {
                    Text(
                        text = stringResource(id = R.string.settings_title_reset_settings),
                        color = MaterialTheme.colorScheme.error,
                    )
                },
                subtitle = { Text(text = stringResource(id = R.string.settings_description_reset_settings)) },
                onClick = { asked = true },
            )
            FactoryResetWarning(Modifier.padding(start = 16.dp, end = 16.dp, top = 4.dp, bottom = 12.dp))
        }
    }
    if (asked) FactoryResetDialog(onDismiss = { asked = false }, onReset = onReset)
}

/** On TV, the setup that fits the TV (it may have no folder picker). */
fun rerunFirstLaunchSetup(context: Context) {
    if (TVHelper.isTV(context)) TVSetupActivity.start(context, review = true) else FirstLaunchSetup.show()
}

/** What is lost, next to the row. */
@Composable
fun FactoryResetWarning(modifier: Modifier = Modifier) {
    WarningBox(text = stringResource(id = R.string.reset_settings_warning_message_description), modifier = modifier)
}

@Composable
fun FactoryResetDialog(
    onDismiss: () -> Unit,
    onReset: () -> Unit,
) {
    AlertDialog(
        title = { Text(stringResource(id = R.string.reset_settings_warning_message_title)) },
        text = { Text(stringResource(id = R.string.reset_settings_warning_message_description)) },
        onDismissRequest = onDismiss,
        confirmButton = {
            TextButton(
                onClick = {
                    onDismiss()
                    onReset()
                },
                colors = ButtonDefaults.textButtonColors(contentColor = MaterialTheme.colorScheme.error),
            ) {
                Text(text = stringResource(id = R.string.reset_all_systems_action))
            }
        },
        dismissButton = {
            TextButton(onClick = onDismiss) {
                Text(text = stringResource(id = R.string.cancel))
            }
        },
    )
}
