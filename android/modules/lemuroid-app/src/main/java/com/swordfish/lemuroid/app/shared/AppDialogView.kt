package com.swordfish.lemuroid.app.shared

import android.app.Activity
import android.view.ViewGroup
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.text.selection.SelectionContainer
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.ComposeView
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.DialogProperties
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.AppTheme
import com.swordfish.lemuroid.lib.android.AppDialog

/** NeoBandit: shows [dialog] over [activity], which can be any of the app's. Returns what closes it. */
fun showDialogOver(
    activity: Activity,
    dialog: AppDialog,
): () -> Unit {
    var over = false
    // The dialog has its own window: this only holds it, and goes with the screen.
    val view = ComposeView(activity)
    val close = {
        over = true
        (view.parent as? ViewGroup)?.removeView(view)
        Unit
    }
    val answer = { then: () -> Unit ->
        if (!over) {
            close()
            then()
        }
    }
    view.isFocusable = false
    view.descendantFocusability = ViewGroup.FOCUS_BLOCK_DESCENDANTS
    view.setContent {
        DisposableEffect(Unit) { onDispose { if (!over) dialog.onLost() } }
        AppTheme {
            AppDialogContent(
                dialog = dialog,
                onConfirm = { if (dialog.staysOpen) dialog.onConfirm() else answer(dialog.onConfirm) },
                onDismiss = { answer(dialog.onDismiss) },
            )
        }
    }
    activity.addContentView(view, ViewGroup.LayoutParams(0, 0))
    return close
}

@Composable
private fun AppDialogContent(
    dialog: AppDialog,
    onConfirm: () -> Unit,
    onDismiss: () -> Unit,
) {
    val canLeave = dialog.dismiss != null
    AlertDialog(
        onDismissRequest = onDismiss,
        properties = DialogProperties(dismissOnBackPress = canLeave, dismissOnClickOutside = canLeave),
        title = dialog.title?.let { { Text(it) } },
        text = {
            Column(
                modifier = Modifier.verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(20.dp),
            ) {
                Text(dialog.message)
                dialog.code?.let { code ->
                    SelectionContainer {
                        Text(
                            text = code,
                            modifier = Modifier.fillMaxWidth(),
                            color = MaterialTheme.colorScheme.onSurface,
                            fontFamily = FontFamily.Monospace,
                            textAlign = TextAlign.Center,
                            style = MaterialTheme.typography.headlineMedium,
                        )
                    }
                }
            }
        },
        confirmButton = { dialog.confirm?.let { TextButton(onClick = onConfirm) { Text(it) } } },
        dismissButton = dialog.dismiss?.let { { TextButton(onClick = onDismiss) { Text(it) } } },
    )
}
