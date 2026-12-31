package com.swordfish.lemuroid.app.mobile.feature.main

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.WarningBox
import com.swordfish.lemuroid.lib.library.db.entity.Game

/** NeoBandit: asks before a game's files are deleted, naming them. On TV too. */
@Composable
fun DeleteGameDialog(
    game: Game,
    filesOf: suspend (Game) -> List<String>,
    onDismiss: () -> Unit,
    onConfirm: () -> Unit,
) {
    val files by produceState<List<String>?>(null, game) { value = filesOf(game) }

    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text(stringResource(R.string.game_context_menu_delete)) },
        text = {
            Column(
                modifier = Modifier.verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(12.dp),
            ) {
                Text(stringResource(R.string.delete_game_message))
                val names = files.orEmpty()
                Text(
                    text = (names.take(MOST_NAMES) + listOfNotNull(more(names.size))).joinToString("\n"),
                    color = MaterialTheme.colorScheme.onSurface,
                )
                WarningBox(stringResource(R.string.delete_game_warning))
            }
        },
        confirmButton = {
            TextButton(
                onClick = onConfirm,
                enabled = files != null,
                colors = ButtonDefaults.textButtonColors(contentColor = MaterialTheme.colorScheme.error),
            ) {
                Text(stringResource(R.string.game_context_menu_delete))
            }
        },
        dismissButton = {
            // With a remote or a controller, it starts on what loses nothing.
            val cancel = remember { FocusRequester() }
            LaunchedEffect(Unit) { runCatching { cancel.requestFocus() } }
            TextButton(onClick = onDismiss, modifier = Modifier.focusRequester(cancel)) {
                Text(stringResource(R.string.cancel))
            }
        },
    )
}

private fun more(count: Int): String? = if (count > MOST_NAMES) "+${count - MOST_NAMES}" else null

private const val MOST_NAMES = 5
