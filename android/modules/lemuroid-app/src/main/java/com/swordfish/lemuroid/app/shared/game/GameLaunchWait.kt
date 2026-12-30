package com.swordfish.lemuroid.app.shared.game

import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.SideEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.window.Dialog
import androidx.compose.ui.window.DialogProperties
import androidx.compose.ui.window.DialogWindowProvider
import com.swordfish.lemuroid.app.shared.library.WorkProgress
import com.swordfish.lemuroid.app.shared.loading.LoadingLayer
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.MutableStateFlow

/**
 * NeoBandit: what a game that was opened is waiting for. Kept here, not in a screen: it's still there when the
 * screen is recreated (rotation).
 */
class GameLaunchWait(
    val message: String,
    /** The button's text: what it does, instead of waiting. */
    val action: Int,
    val onAction: () -> Unit,
    /** Back: the game isn't opened. */
    val onCancel: () -> Unit,
    /** How far it is, when it's known. */
    val progress: Flow<WorkProgress.Progress?>,
) {
    companion object {
        val current = MutableStateFlow<GameLaunchWait?>(null)
    }
}

/** NeoBandit: over the whole app while a game waits to be opened. In its own window: nothing behind it can be used. */
@Composable
fun GameLaunchLayer() {
    val wait by GameLaunchWait.current.collectAsState()
    if (!isLong(wait != null)) return
    wait?.let { now ->
        Dialog(
            onDismissRequest = now.onCancel,
            properties =
                DialogProperties(
                    dismissOnClickOutside = false,
                    usePlatformDefaultWidth = false,
                    decorFitsSystemWindows = false,
                ),
        ) {
            // The layer is what's between the app and the text.
            val window = (LocalView.current.parent as? DialogWindowProvider)?.window
            SideEffect { window?.setDimAmount(0f) }
            val progress by now.progress.collectAsState(null)
            LoadingLayer(now.message, stringResource(now.action), now.onAction, progress)
        }
    }
}

/** [waiting] for a while: most waits are over before there's anything to read. */
@Composable
fun isLong(waiting: Boolean): Boolean {
    var long by remember { mutableStateOf(false) }
    LaunchedEffect(waiting) {
        if (waiting) delay(SHOWN_AFTER_MS)
        long = waiting
    }
    return long
}

private const val SHOWN_AFTER_MS = 400L
