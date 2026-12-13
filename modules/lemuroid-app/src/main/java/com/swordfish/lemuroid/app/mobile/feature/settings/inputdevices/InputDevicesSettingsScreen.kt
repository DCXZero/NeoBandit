package com.swordfish.lemuroid.app.mobile.feature.settings.inputdevices

import android.content.Context
import android.content.Intent
import android.view.InputDevice
import android.view.KeyEvent
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.input.GamePadBindingActivity
import com.swordfish.lemuroid.app.mobile.feature.input.GamePadShortcutBindingActivity
import com.swordfish.lemuroid.app.mobile.feature.settings.cores.ResetDialog
import com.swordfish.lemuroid.app.shared.input.InputBindingUpdater
import com.swordfish.lemuroid.app.shared.input.InputKey
import com.swordfish.lemuroid.app.shared.input.ShortcutBindingUpdater
import com.swordfish.lemuroid.app.shared.input.lemuroiddevice.LemuroidInputDeviceGamePad
import com.swordfish.lemuroid.app.shared.input.lemuroiddevice.getLemuroidInputDevice
import com.swordfish.lemuroid.app.shared.settings.GameShortcut
import com.swordfish.lemuroid.app.shared.settings.GameShortcutType
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidCardSettingsGroup
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsMenuLink
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsPage
import com.swordfish.lemuroid.app.utils.android.settings.LemuroidSettingsSwitch
import com.swordfish.lemuroid.app.utils.android.settings.booleanPreferenceState

@Composable
fun InputDevicesSettingsScreen(
    modifier: Modifier = Modifier,
    viewModel: InputDevicesSettingsViewModel,
) {
    val state =
        viewModel.uiState
            .collectAsState(InputDevicesSettingsViewModel.State())
            .value

    LemuroidSettingsPage(modifier = modifier.fillMaxSize()) {
        EnabledDeviceCategory(state)
        // Lemuroid-S: with more than one connected controller, each one's buttons start hidden (every
        // time the page opens), so all of them fit on screen.
        val collapsible = state.bindings.size > 1
        state.bindings.forEach { (device, bindings) ->
            DeviceBindingCategory(device, bindings, collapsible)
        }
        state.disconnected.forEach { device ->
            DisconnectedDeviceCategory(device, onForget = { viewModel.forgetController(device.descriptor) })
        }
        GeneralOptionsCategory(viewModel)
    }
}

@Composable
private fun DeviceBindingCategory(
    device: InputDevice,
    bindings: InputDevicesSettingsViewModel.BindingsView,
    collapsible: Boolean,
) {
    val context = LocalContext.current
    val customizableKeys = device.getLemuroidInputDevice().getCustomizableKeys()
    var expanded by remember(device.descriptor) { mutableStateOf(false) }

    LemuroidCardSettingsGroup(title = { Text(text = device.name) }) {
        if (collapsible) {
            val label = if (expanded) R.string.settings_gamepad_hide_buttons else R.string.settings_gamepad_show_buttons
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(label)) },
                onClick = { expanded = !expanded },
            )
            if (!expanded) return@LemuroidCardSettingsGroup
        }
        customizableKeys.forEach { retroKey ->
            val inputKey = bindings.keys[retroKey] ?: InputKey(KeyEvent.KEYCODE_UNKNOWN)

            LemuroidSettingsMenuLink(
                title = { Text(text = retroKey.displayName(LocalContext.current)) },
                subtitle = { Text(text = inputKey.displayName()) },
                onClick = {
                    val intent =
                        Intent(context, GamePadBindingActivity::class.java).apply {
                            putExtra(InputBindingUpdater.REQUEST_DEVICE, device)
                            putExtra(InputBindingUpdater.REQUEST_RETRO_KEY, retroKey.keyCode)
                        }
                    context.startActivity(intent)
                },
            )
        }

        bindings.shortcuts.forEach {
            DeviceShortcutBinding(context, device, it)
        }
    }
}

/**
 * Lemuroid-S: a controller used before but not connected now: collapsed by default; expanded, its
 * saved buttons and shortcuts are listed, greyed out, and it can be forgotten.
 */
@Composable
private fun DisconnectedDeviceCategory(
    device: InputDevicesSettingsViewModel.DisconnectedView,
    onForget: () -> Unit,
) {
    var expanded by rememberSaveable(device.descriptor) { mutableStateOf(false) }
    val context = LocalContext.current
    val notSet = stringResource(R.string.settings_gamepad_not_set)
    val default = stringResource(R.string.settings_gamepad_default)

    LemuroidCardSettingsGroup(title = { Text(text = device.name) }) {
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(R.string.settings_gamepad_disconnected)) },
            subtitle = {
                Text(
                    text =
                        stringResource(
                            if (expanded) {
                                R.string.settings_gamepad_hide_buttons
                            } else {
                                R.string.settings_gamepad_show_buttons
                            },
                        ),
                )
            },
            onClick = { expanded = !expanded },
        )
        if (expanded) {
            LemuroidInputDeviceGamePad.CUSTOMIZABLE_KEYS.forEach { retroKey ->
                val keys = device.keys
                val value =
                    when {
                        keys == null -> {
                            default
                        }

                        else -> {
                            keys[retroKey]?.takeIf { it.keyCode != KeyEvent.KEYCODE_UNKNOWN }?.displayName()
                                ?: notSet
                        }
                    }
                LemuroidSettingsMenuLink(
                    enabled = false,
                    title = { Text(text = retroKey.displayName(context)) },
                    subtitle = { Text(text = value) },
                    onClick = { },
                )
            }
            GameShortcutType.entries.forEach { type ->
                val keys = device.shortcuts[type]
                val value =
                    when {
                        keys != null -> keys.joinToString(" + ") { it.displayName() }
                        type == GameShortcutType.MENU -> default
                        else -> notSet
                    }
                LemuroidSettingsMenuLink(
                    enabled = false,
                    title = { Text(text = type.displayName(context)) },
                    subtitle = { Text(text = value) },
                    onClick = { },
                )
            }
            LemuroidSettingsMenuLink(
                title = { Text(text = stringResource(R.string.settings_gamepad_forget)) },
                onClick = onForget,
            )
        }
    }
}

@Composable
private fun DeviceShortcutBinding(
    context: Context,
    device: InputDevice,
    shortcut: GameShortcut,
) {
    LemuroidSettingsMenuLink(
        title = { Text(text = shortcut.type.displayName(context)) },
        subtitle = {
            Text(text = shortcut.name.ifEmpty { stringResource(R.string.settings_gamepad_not_set) })
        },
        onClick = {
            val intent =
                Intent(context, GamePadShortcutBindingActivity::class.java).apply {
                    putExtra(ShortcutBindingUpdater.REQUEST_DEVICE, device)
                    putExtra(ShortcutBindingUpdater.REQUEST_SHORTCUT_TYPE, shortcut.type.name)
                }
            context.startActivity(intent)
        },
    )
}

@Composable
private fun EnabledDeviceCategory(state: InputDevicesSettingsViewModel.State) {
    LemuroidCardSettingsGroup(title = { Text(text = stringResource(R.string.settings_gamepad_category_enabled)) }) {
        if (state.devices.isEmpty()) {
            LemuroidSettingsMenuLink(
                enabled = false,
                title = { Text(text = stringResource(R.string.settings_gamepad_no_devices)) },
                subtitle = { Text(text = stringResource(R.string.settings_gamepad_no_devices_description)) },
                onClick = { },
            )
        }
        state.devices.forEach { device ->
            LemuroidSettingsSwitch(
                state = booleanPreferenceState(key = device.key, default = device.enabledByDefault),
                title = { Text(text = device.name) },
            )
        }
    }
}

@Composable
private fun GeneralOptionsCategory(viewModel: InputDevicesSettingsViewModel) {
    LemuroidCardSettingsGroup(title = { Text(text = stringResource(R.string.settings_gamepad_category_general)) }) {
        var confirmReset by rememberSaveable { mutableStateOf(false) }
        LemuroidSettingsMenuLink(
            title = { Text(text = stringResource(R.string.settings_gamepad_title_reset_bindings)) },
            onClick = { confirmReset = true },
        )
        if (confirmReset) {
            ResetDialog(
                message = stringResource(R.string.settings_gamepad_reset_bindings_message),
                onDismiss = { confirmReset = false },
                onConfirm = {
                    confirmReset = false
                    viewModel.resetAllBindings()
                },
            )
        }
    }
}
