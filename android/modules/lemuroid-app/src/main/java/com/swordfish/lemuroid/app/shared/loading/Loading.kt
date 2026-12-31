package com.swordfish.lemuroid.app.shared.loading

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.State
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.withFrameMillis
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.drawIntoCanvas
import androidx.compose.ui.graphics.luminance
import androidx.compose.ui.graphics.nativeCanvas
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.LocalResources
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.LayoutDirection
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.app.shared.library.WorkProgress

/** While a game starts, or everything else waits, in dp. */
internal const val LARGE_LOADING = 96

private const val DARK_LAYER = 0xE60A0A0A
private const val LIGHT_LAYER = 0xE6F5F5F5

/**
 * NeoBandit: the raccoon looking around over its bar, [size] wide. For pages and dialogs; [LoadingBar] is for small
 * places. [progress]: from 0 to 1, when it's known.
 */
@Composable
fun LoadingAnimation(
    modifier: Modifier = Modifier,
    size: Dp = 64.dp,
    dark: Boolean = isDark(),
    progress: Float? = null,
) {
    val painter = rememberPainter(dark)
    val high = with(LocalDensity.current) { painter.highOf(size.toPx()).toDp() }
    val frame = frames()
    Canvas(modifier = modifier.size(size, high)) {
        frame.value
        val mirrored = layoutDirection == LayoutDirection.Rtl
        drawIntoCanvas { painter.drawRaccoon(it.nativeCanvas, this.size.width, progress, mirrored) }
    }
}

/** NeoBandit: only the animation's bar; its glow goes past its edges. [progress]: from 0 to 1, when it's known. */
@Composable
fun LoadingBar(
    modifier: Modifier = Modifier.size(48.dp, 5.dp),
    progress: (() -> Float)? = null,
    dark: Boolean = isDark(),
) {
    val painter = rememberPainter(dark)
    val frame = if (progress == null) frames() else null
    Canvas(modifier = modifier) {
        frame?.value
        val done = progress?.invoke()?.coerceIn(0f, 1f)
        val mirrored = layoutDirection == LayoutDirection.Rtl
        drawIntoCanvas { painter.drawBar(it.nativeCanvas, size.width, size.height, done, mirrored) }
    }
}

/**
 * Over a game or the whole app while everything waits: on dark, what's behind the FPS and the messages, too;
 * on light, the page's color. [action]: the text of a button, which has the focus.
 */
@Composable
fun LoadingLayer(
    message: String,
    action: String? = null,
    onAction: () -> Unit = {},
    progress: WorkProgress.Progress? = null,
) {
    LoadingPanel(message, Modifier.background(Color(if (isDark()) DARK_LAYER else LIGHT_LAYER)), progress) {
        if (action != null) {
            val focus = remember { FocusRequester() }
            LaunchedEffect(Unit) { runCatching { focus.requestFocus() } }
            OutlinedButton(onClick = onAction, modifier = Modifier.focusRequester(focus)) { Text(action) }
        }
    }
}

/** The large animation with a message, in the middle of the screen. */
@Composable
fun LoadingPanel(
    message: String,
    modifier: Modifier = Modifier,
    progress: WorkProgress.Progress? = null,
    below: @Composable () -> Unit = {},
) {
    Box(
        modifier = modifier.fillMaxSize(),
        contentAlignment = Alignment.Center,
    ) {
        Column(
            modifier = Modifier.padding(24.dp),
            verticalArrangement = Arrangement.spacedBy(28.dp),
            horizontalAlignment = Alignment.CenterHorizontally,
        ) {
            LoadingAnimation(size = LARGE_LOADING.dp, progress = progress?.part)
            Column(
                verticalArrangement = Arrangement.spacedBy(6.dp),
                horizontalAlignment = Alignment.CenterHorizontally,
            ) {
                Text(
                    text = message,
                    color = MaterialTheme.colorScheme.onSurface,
                    textAlign = TextAlign.Center,
                    style = MaterialTheme.typography.titleMedium,
                )
                // Files that are synced or imported aren't something to count for the user.
                if (progress != null && progress.bytes && progress.all > 0) {
                    Text(
                        text = WorkProgress.amountOf(LocalContext.current, progress),
                        color = MaterialTheme.colorScheme.onSurfaceVariant,
                        style = MaterialTheme.typography.bodyMedium,
                    )
                }
            }
            below()
        }
    }
}

@Composable
private fun rememberPainter(dark: Boolean): LoadingPainter {
    val resources = LocalResources.current
    return remember(resources, dark) { LoadingPainter(resources, dark) }
}

/** Changes with each frame, for what reads it to be drawn again. */
@Composable
private fun frames(): State<Long> {
    val frame = remember { mutableLongStateOf(0) }
    LaunchedEffect(Unit) { while (true) withFrameMillis { frame.longValue = it } }
    return frame
}

@Composable
private fun isDark() = MaterialTheme.colorScheme.surface.luminance() < 0.5f
