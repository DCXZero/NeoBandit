package com.swordfish.lemuroid.app.utils.android.settings

import androidx.compose.foundation.LocalIndication
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsFocusedAsState
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.selection.selectableGroup
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.ProvideTextStyle
import androidx.compose.material3.RadioButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.compositionLocalOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import com.alorma.compose.settings.storage.base.SettingValueState
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.rememberIsTV
import com.swordfish.lemuroid.app.shared.withSymbols
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

/** NeoBandit: a list setting's choices, shown on their own page instead of in a dialog. */
class SettingsChoice(
    val title: @Composable () -> Unit,
    val items: List<String>,
    val selected: Int,
    val onSelect: (Int) -> Unit,
    /** Shown above the choices (e.g. a warning). */
    val description: (@Composable () -> Unit)? = null,
    /** NeoBandit: shown under the choices (e.g. an action button). */
    val footer: (@Composable () -> Unit)? = null,
)

/** When set (the in-game menu), list settings open their choices with it instead of a dialog. */
val LocalSettingsChoicePage = compositionLocalOf<((SettingsChoice) -> Unit)?> { null }

/** The choices of a list setting as a page: one row each, the current one marked. */
@Composable
fun SettingsChoicePage(
    choice: SettingsChoice,
    onDone: () -> Unit,
) {
    Column(
        modifier =
            Modifier
                .fillMaxWidth()
                .verticalScroll(rememberScrollState())
                .selectableGroup(),
    ) {
        choice.description?.let { description ->
            Box(modifier = Modifier.padding(horizontal = 16.dp, vertical = 8.dp)) {
                ProvideTextStyle(
                    MaterialTheme.typography.bodyMedium.copy(color = MaterialTheme.colorScheme.onSurfaceVariant),
                ) { description() }
            }
        }
        choice.items.forEachIndexed { index, item ->
            Row(
                modifier =
                    Modifier
                        .fillMaxWidth()
                        .height(56.dp)
                        .selectable(
                            role = Role.RadioButton,
                            selected = index == choice.selected,
                            onClick = {
                                choice.onSelect(index)
                                onDone()
                            },
                        ).padding(horizontal = 16.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                RadioButton(selected = index == choice.selected, onClick = null)
                Text(
                    text = withSymbols(item),
                    style = MaterialTheme.typography.bodyLarge,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis,
                    modifier = Modifier.padding(start = 16.dp),
                )
            }
        }
        choice.footer?.invoke()
    }
}

@Composable
fun LemuroidSettingsList(
    enabled: Boolean = true,
    state: SettingValueState<Int>,
    title: @Composable () -> Unit,
    items: List<String>,
    icon: (@Composable () -> Unit)? = null,
    useSelectedValueAsSubtitle: Boolean = true,
    subtitle: (@Composable () -> Unit)? = null,
    closeDialogDelay: Long = 200,
    action: (@Composable () -> Unit)? = null,
    onLongClick: (() -> Unit)? = null,
    onItemSelected: ((Int, String) -> Unit)? = null,
    /** NeoBandit: drawn before an item's name in the dialog (e.g. a colour dot). */
    itemLeading: (@Composable (Int) -> Unit)? = null,
    /** NeoBandit: shown at the top of the dialog, above the choices (e.g. a warning). */
    dialogHeader: (@Composable () -> Unit)? = null,
    /** NeoBandit: a second, smaller line under an item's name (e.g. the chosen folder). */
    itemSubtitles: List<String?>? = null,
    /** NeoBandit: shown under the choices on the in-game choice page (e.g. an action button). */
    choiceFooter: (@Composable () -> Unit)? = null,
) {
    if (state.value >= items.size) {
        throw IndexOutOfBoundsException("Current value for $title list setting cannot be grater than items size")
    }

    var showDialog by remember { mutableStateOf(false) }

    val safeSubtitle =
        if (state.value >= 0 && useSelectedValueAsSubtitle) {
            {
                Text(
                    text = withSymbols(itemSubtitles?.getOrNull(state.value) ?: items[state.value]),
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis,
                )
            }
        } else {
            subtitle
        }

    val choicePage = LocalSettingsChoicePage.current
    LemuroidSettingsMenuLink(
        enabled = enabled,
        icon = icon,
        title = title,
        subtitle = safeSubtitle,
        action = action,
        onLongClick = onLongClick,
        value = if (choicePage != null && !useSelectedValueAsSubtitle) items.getOrNull(state.value) else null,
        onClick = {
            if (choicePage != null) {
                choicePage(
                    SettingsChoice(
                        title = title,
                        items = items,
                        selected = state.value,
                        onSelect = { index ->
                            if (index != state.value) state.value = index
                            onItemSelected?.invoke(index, items[index])
                        },
                        description = dialogHeader ?: subtitle,
                        footer = choiceFooter,
                    ),
                )
            } else {
                showDialog = true
            }
        },
    )

    if (!showDialog) return

    val coroutineScope = rememberCoroutineScope()
    val scrollState = rememberScrollState()
    // NeoBandit: on TV the rows get some room inside, so the focus outline stays clear of the radio buttons.
    val isTV = rememberIsTV()
    val tvRowPadding = if (isTV) Modifier.padding(horizontal = 12.dp) else Modifier
    // With a remote, the chosen value takes the focus when the dialog opens.
    val selectedFocus = remember { FocusRequester() }
    val initialIndex = remember { state.value }
    if (isTV) {
        LaunchedEffect(Unit) {
            repeat(DIALOG_FOCUS_TRIES) {
                delay(DIALOG_FOCUS_DELAY_MS)
                if (runCatching { selectedFocus.requestFocus() }.isSuccess) return@LaunchedEffect
            }
        }
    }
    val onSelected: (Int, Boolean) -> Unit = { selectedIndex, updateState ->
        coroutineScope.launch {
            if (updateState) state.value = selectedIndex
            delay(closeDialogDelay)
            showDialog = false
        }
    }

    AlertDialog(
        title = title,
        text = {
            Column(
                modifier =
                    Modifier
                        .fillMaxWidth()
                        .verticalScroll(scrollState)
                        .selectableGroup(),
            ) {
                if (dialogHeader != null) {
                    dialogHeader()
                    Spacer(modifier = Modifier.size(12.dp))
                }
                if (subtitle != null) {
                    subtitle()
                    Spacer(modifier = Modifier.size(8.dp))
                }

                items.forEachIndexed { index, item ->
                    val isSelected by rememberUpdatedState(newValue = state.value == index)
                    Row(
                        modifier =
                            Modifier
                                .fillMaxWidth()
                                .heightIn(min = 56.dp)
                                .selectable(
                                    role = Role.RadioButton,
                                    selected = isSelected,
                                    onClick = {
                                        onSelected(index, !isSelected)
                                        onItemSelected?.invoke(index, items[index])
                                    },
                                ).then(tvRowPadding)
                                .then(
                                    if (isTV &&
                                        index == initialIndex
                                    ) {
                                        Modifier.focusRequester(selectedFocus)
                                    } else {
                                        Modifier
                                    },
                                ),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        RadioButton(
                            selected = isSelected,
                            onClick = null,
                        )
                        itemLeading?.let {
                            Spacer(modifier = Modifier.size(16.dp))
                            it(index)
                        }
                        Column(modifier = Modifier.padding(start = 16.dp)) {
                            Text(text = withSymbols(item), style = MaterialTheme.typography.bodyLarge)
                            itemSubtitles?.getOrNull(index)?.let {
                                Text(
                                    text = it,
                                    style = MaterialTheme.typography.bodySmall,
                                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                                    maxLines = 1,
                                    overflow = TextOverflow.Ellipsis,
                                )
                            }
                        }
                    }
                }
            }
        },
        onDismissRequest = { showDialog = false },
        confirmButton = {},
        dismissButton = {},
    )
}

/**
 * NeoBandit: a list setting's choices shown right on a page (no dialog): one row each, the current
 * one marked. [itemLeading] is drawn before a name (e.g. a colour dot).
 */
@Composable
fun SettingsRadioRows(
    state: SettingValueState<Int>,
    items: List<String>,
    enabled: Boolean = true,
    itemLeading: (@Composable (Int) -> Unit)? = null,
    onItemSelected: ((Int) -> Unit)? = null,
) {
    val tvPage = LocalTVSettingsPage.current
    Column(modifier = Modifier.fillMaxWidth().selectableGroup()) {
        items.forEachIndexed { index, item ->
            val interaction = remember { MutableInteractionSource() }
            val focused by interaction.collectIsFocusedAsState()
            Row(
                modifier =
                    Modifier
                        .fillMaxWidth()
                        .height(52.dp)
                        .selectable(
                            interactionSource = interaction,
                            indication = if (tvPage) null else LocalIndication.current,
                            enabled = enabled,
                            role = Role.RadioButton,
                            selected = state.value == index,
                            onClick = {
                                if (state.value != index) state.value = index
                                onItemSelected?.invoke(index)
                            },
                        ).tvRowBackground(focused, enabled)
                        .padding(horizontal = if (tvPage) 0.dp else 16.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                TVRowColors(focused) {
                    RadioButton(selected = state.value == index, onClick = null, enabled = enabled)
                    if (itemLeading != null) {
                        Box(modifier = Modifier.padding(start = 16.dp)) { itemLeading(index) }
                    }
                    Text(
                        text = withSymbols(item),
                        style = MaterialTheme.typography.bodyLarge,
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis,
                        modifier = Modifier.padding(start = 16.dp),
                        color =
                            if (enabled) {
                                MaterialTheme.colorScheme.onSurface
                            } else {
                                MaterialTheme.colorScheme.onSurface.copy(alpha = 0.38f)
                            },
                    )
                }
            }
        }
    }
}

private const val DIALOG_FOCUS_TRIES = 5
private const val DIALOG_FOCUS_DELAY_MS = 50L
