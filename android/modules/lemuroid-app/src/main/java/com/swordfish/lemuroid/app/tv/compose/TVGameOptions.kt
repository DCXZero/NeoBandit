package com.swordfish.lemuroid.app.tv.compose

import android.content.Intent
import android.net.Uri
import android.widget.Toast.LENGTH_LONG
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Clear
import androidx.compose.material.icons.filled.Delete
import androidx.compose.material.icons.filled.Edit
import androidx.compose.material.icons.filled.Image
import androidx.compose.material.icons.filled.PlayArrow
import androidx.compose.material.icons.filled.RestartAlt
import androidx.compose.material.icons.filled.Star
import androidx.compose.material.icons.filled.StarBorder
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.main.CustomNameDialog
import com.swordfish.lemuroid.app.mobile.feature.main.DeleteGameDialog
import com.swordfish.lemuroid.app.shared.GameInteractor
import com.swordfish.lemuroid.app.shared.notices.AppNotices
import com.swordfish.lemuroid.lib.library.db.entity.Game
import kotlinx.coroutines.cancel
import kotlinx.coroutines.launch
import androidx.compose.material3.AlertDialog as M3AlertDialog
import androidx.compose.material3.MaterialTheme as M3Theme
import androidx.compose.material3.Text as M3Text
import androidx.compose.material3.TextButton as M3TextButton
import androidx.tv.material3.LocalContentColor as TVLocalContentColor

@Composable
internal fun GameOptionsDialog(
    game: Game,
    gameInteractor: GameInteractor,
    onDismiss: () -> Unit,
) {
    val context = LocalContext.current
    var renaming by remember { mutableStateOf(false) }
    var deleting by remember { mutableStateOf(false) }
    val coverPicker =
        rememberLauncherForActivityResult(ActivityResultContracts.GetContent()) { uri: Uri? ->
            if (uri != null) {
                runCatching {
                    context.contentResolver.takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION)
                }
                gameInteractor.onSetCustomCoverUri(game, uri.toString())
                onDismiss()
            }
        }
    if (renaming) {
        CustomNameDialog(
            initialName = game.customName ?: game.fileName.substringBeforeLast('.'),
            onDismiss = { renaming = false },
            onConfirm = { name ->
                gameInteractor.onSetCustomName(game, name)
                onDismiss()
            },
        )
        return
    }
    if (deleting) {
        DeleteGameDialog(
            game = game,
            filesOf = gameInteractor::filesOf,
            onDismiss = { deleting = false },
            onConfirm = {
                gameInteractor.onDeleteGame(game)
                onDismiss()
            },
        )
        return
    }

    fun act(block: () -> Unit): () -> Unit =
        {
            block()
            onDismiss()
        }
    M3AlertDialog(
        onDismissRequest = onDismiss,
        title = { M3Text(game.displayName(), maxLines = 2, overflow = TextOverflow.Ellipsis) },
        text = {
            val firstAction = remember { FocusRequester() }
            LaunchedEffect(Unit) { firstAction.tryFocus() }
            CompositionLocalProvider(TVLocalContentColor provides M3Theme.colorScheme.onSurface) {
                Column(
                    modifier = Modifier.verticalScroll(rememberScrollState()),
                    verticalArrangement = Arrangement.spacedBy(2.dp),
                ) {
                    TVListRow(
                        stringResource(R.string.game_context_menu_resume),
                        act { gameInteractor.onGamePlay(game) },
                        Modifier.focusRequester(firstAction),
                        icon = Icons.Filled.PlayArrow,
                    )
                    TVListRow(
                        stringResource(R.string.game_context_menu_restart),
                        act { gameInteractor.onGameRestart(game) },
                        icon = Icons.Filled.RestartAlt,
                    )
                    if (game.isFavorite) {
                        TVListRow(
                            stringResource(R.string.game_context_menu_remove_from_favorites),
                            act { gameInteractor.onFavoriteToggle(game, false) },
                            icon = Icons.Filled.StarBorder,
                        )
                    } else {
                        TVListRow(
                            stringResource(R.string.game_context_menu_add_to_favorites),
                            act { gameInteractor.onFavoriteToggle(game, true) },
                            icon = Icons.Filled.Star,
                        )
                    }
                    if (game.customName != null) {
                        TVListRow(
                            stringResource(R.string.game_context_menu_remove_custom_name),
                            act { gameInteractor.onClearCustomName(game) },
                            icon = Icons.Filled.Clear,
                        )
                    } else {
                        TVListRow(
                            stringResource(R.string.game_context_menu_add_custom_name),
                            { renaming = true },
                            icon = Icons.Filled.Edit,
                        )
                    }
                    if (game.customCoverUri != null) {
                        TVListRow(
                            stringResource(R.string.game_context_menu_remove_custom_artwork),
                            act { gameInteractor.onClearCustomCoverUri(game) },
                            icon = Icons.Filled.Clear,
                        )
                    } else {
                        TVListRow(
                            stringResource(R.string.game_context_menu_add_custom_artwork),
                            {
                                runCatching { coverPicker.launch("image/*") }
                                    .onFailure {
                                        AppNotices.show(context, R.string.tv_no_file_picker, problem = true)
                                    }
                            },
                            icon = Icons.Filled.Image,
                        )
                    }
                    TVListRow(
                        stringResource(R.string.game_context_menu_delete),
                        { deleting = true },
                        icon = Icons.Filled.Delete,
                        danger = true,
                    )
                }
            }
        },
        confirmButton = {
            M3TextButton(onClick = onDismiss) { M3Text(stringResource(android.R.string.cancel)) }
        },
    )
}
