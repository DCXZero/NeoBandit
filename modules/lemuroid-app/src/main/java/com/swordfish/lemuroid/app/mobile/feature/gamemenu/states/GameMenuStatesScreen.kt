package com.swordfish.lemuroid.app.mobile.feature.gamemenu.states

import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.combinedClickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.input.key.onPreviewKeyEvent
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R

@Composable
fun GameMenuStatesScreen(
    viewModel: GameMenuStatesViewModel,
    onStateClicked: (Int) -> Unit,
) {
    val state = viewModel.uiStates.collectAsState(initial = GameMenuStatesViewModel.State())

    var backupsOf by remember { mutableStateOf<GameMenuStatesViewModel.StateEntry?>(null) }

    Column(modifier = Modifier.verticalScroll(rememberScrollState())) {
        state.value.entries.forEach { entry ->
            StateSlotRow(
                entry,
                onClick = { if (entry.onlyBackups) backupsOf = entry else onStateClicked(entry.slot) },
                // NeoBandit: holding the Autosave lists the earlier autosaves kept as backups.
                onLongClick = if (entry.backups.isNotEmpty()) ({ backupsOf = entry }) else null,
            )
        }
    }

    backupsOf?.let { entry ->
        AlertDialog(
            onDismissRequest = { backupsOf = null },
            title = { Text(stringResource(R.string.game_menu_autosave_backups_title)) },
            text = {
                Column(modifier = Modifier.verticalScroll(rememberScrollState())) {
                    entry.backups.forEachIndexed { index, backup ->
                        Column(
                            modifier =
                                Modifier
                                    .fillMaxWidth()
                                    .clickable {
                                        backupsOf = null
                                        onStateClicked(backup.slot)
                                    }.padding(vertical = 12.dp),
                        ) {
                            Text(
                                text = stringResource(R.string.game_menu_state_autosave_backup, index + 1),
                                style = MaterialTheme.typography.titleMedium,
                            )
                            Text(
                                text = backup.description,
                                style = MaterialTheme.typography.bodySmall,
                                color = MaterialTheme.colorScheme.onSurfaceVariant,
                            )
                        }
                    }
                }
            },
            confirmButton = {
                TextButton(onClick = { backupsOf = null }) { Text(stringResource(R.string.cancel)) }
            },
        )
    }
}

/**
 * NeoBandit: holding OK on a TV remote (or A on a controller) does [onLongClick], like holding a
 * finger on the row. The release that follows doesn't also click.
 */
@Composable
private fun Modifier.longPressKey(onLongClick: (() -> Unit)?): Modifier {
    if (onLongClick == null) return this
    var held by remember { mutableStateOf(false) }
    return onPreviewKeyEvent { event ->
        val key = event.nativeKeyEvent
        if (key.keyCode !in SELECT_KEYS) return@onPreviewKeyEvent false
        when {
            key.action == android.view.KeyEvent.ACTION_DOWN && key.repeatCount > 0 -> {
                if (!held) {
                    held = true
                    onLongClick()
                }
                true
            }

            key.action == android.view.KeyEvent.ACTION_UP && held -> {
                held = false
                true
            }

            else -> {
                false
            }
        }
    }
}

private val SELECT_KEYS =
    setOf(
        android.view.KeyEvent.KEYCODE_DPAD_CENTER,
        android.view.KeyEvent.KEYCODE_ENTER,
        android.view.KeyEvent.KEYCODE_NUMPAD_ENTER,
        android.view.KeyEvent.KEYCODE_BUTTON_A,
    )

/**
 * NeoBandit: a state slot: its preview, name and date. The row grows with its text (and the
 * font size setting), so nothing is cut off.
 */
@OptIn(ExperimentalFoundationApi::class)
@Composable
private fun StateSlotRow(
    entry: GameMenuStatesViewModel.StateEntry,
    onClick: () -> Unit,
    onLongClick: (() -> Unit)? = null,
) {
    val alpha = if (entry.enabled) 1f else DISABLED_ALPHA
    Row(
        modifier =
            Modifier
                .fillMaxWidth()
                .heightIn(min = 72.dp)
                .longPressKey(onLongClick)
                .combinedClickable(enabled = entry.enabled, onClick = onClick, onLongClick = onLongClick)
                .padding(horizontal = 16.dp, vertical = 8.dp)
                .alpha(alpha),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        Box(
            modifier =
                Modifier
                    .size(PREVIEW_SIZE)
                    .clip(MaterialTheme.shapes.small)
                    .background(MaterialTheme.colorScheme.surfaceVariant),
        ) {
            if (entry.preview != null) {
                Image(
                    modifier = Modifier.fillMaxSize(),
                    bitmap = entry.preview.asImageBitmap(),
                    contentScale = ContentScale.Crop,
                    contentDescription = null,
                )
            }
        }
        Column(modifier = Modifier.weight(1f)) {
            Text(text = entry.title, style = MaterialTheme.typography.titleMedium)
            Text(
                text = entry.description,
                style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
        }
    }
}

private val PREVIEW_SIZE = 56.dp
private const val DISABLED_ALPHA = 0.38f
