package com.swordfish.lemuroid.app.mobile.feature.game

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.displayCutout
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.LiveRegionMode
import androidx.compose.ui.semantics.liveRegion
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.shared.game.BaseGameScreenViewModel
import com.swordfish.lemuroid.app.shared.game.GameMessage
import com.swordfish.lemuroid.app.shared.loading.LoadingBar
import kotlinx.coroutines.delay

/**
 * NeoBandit: a message over the game, as on desktop (Player::drawTexts): with the look of the FPS overlay, in the
 * bottom left corner, or in the middle ([centered]) where the touch controls are. [busy]: the game waits meanwhile.
 */
@Composable
internal fun GameMessageOverlay(
    viewModel: BaseGameScreenViewModel,
    busy: Boolean,
    centered: Boolean,
) {
    val message by viewModel.message.collectAsState()
    LaunchedEffect(message) {
        if (message == null) return@LaunchedEffect
        delay(MESSAGE_MS)
        viewModel.takeMessage()
    }
    GameMessageOverlay(message, busy, centered)
}

@Composable
internal fun GameMessageOverlay(
    message: GameMessage?,
    busy: Boolean,
    centered: Boolean,
) {
    // Still there while it fades out.
    var last by remember { mutableStateOf(message) }
    if (message != null) last = message
    Box(
        modifier = Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.displayCutout).padding(8.dp),
        contentAlignment = if (centered) Alignment.BottomCenter else Alignment.BottomStart,
    ) {
        Column(
            verticalArrangement = Arrangement.spacedBy(8.dp),
            horizontalAlignment = if (centered) Alignment.CenterHorizontally else Alignment.Start,
        ) {
            AnimatedVisibility(
                visible = message != null,
                enter = fadeIn(tween(FADE_IN_MS)),
                exit = fadeOut(tween(FADE_OUT_MS)),
            ) {
                last?.let { MessagePanel(it, Modifier.semantics { liveRegion = LiveRegionMode.Polite }) }
            }
            AnimatedVisibility(
                visible = busy,
                enter = fadeIn(tween(FADE_IN_MS)),
                exit = fadeOut(tween(FADE_IN_MS)),
            ) {
                BusyPanel()
            }
        }
    }
}

/** While the game is saved, loaded, restarted or closed: it stands still, and has to be seen. */
@Composable
private fun BusyPanel() {
    Row(
        modifier = Modifier.overlayPanel().padding(horizontal = 12.dp, vertical = 9.dp),
        horizontalArrangement = Arrangement.spacedBy(12.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        LoadingBar(dark = true)
        Text(
            text = stringResource(R.string.game_busy),
            color = OVERLAY_TEXT,
            style = MaterialTheme.typography.labelLarge,
        )
    }
}

/** The speed of fast-forward for as long as it's on, in the top corner that the FPS don't use. */
@Composable
internal fun FastForwardOverlay(
    speed: Int,
    right: Boolean,
) {
    if (speed <= 1) return
    Box(
        modifier = Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.displayCutout).padding(8.dp),
        contentAlignment = if (right) Alignment.TopEnd else Alignment.TopStart,
    ) {
        MessagePanel(GameMessage("x$speed", R.drawable.ic_menu_fast_forward))
    }
}

@Composable
private fun MessagePanel(
    message: GameMessage,
    modifier: Modifier = Modifier,
) {
    val style = MaterialTheme.typography.labelLarge
    Row(
        modifier =
            modifier
                .widthIn(max = 480.dp)
                .overlayPanel()
                .padding(horizontal = 10.dp, vertical = 7.dp),
        horizontalArrangement = Arrangement.spacedBy(8.dp),
    ) {
        // Level with the first line.
        Box(
            modifier = Modifier.heightIn(min = with(LocalDensity.current) { style.lineHeight.toDp() }),
            contentAlignment = Alignment.Center,
        ) {
            Icon(
                painter = painterResource(message.icon),
                contentDescription = null,
                // The one of a problem has its own colors.
                tint = if (message.isProblem) Color.Unspecified else OVERLAY_TEXT,
                modifier = Modifier.size(18.dp),
            )
        }
        Text(text = message.text, style = style, color = OVERLAY_TEXT)
    }
}

private const val MESSAGE_MS = 3000L
private const val FADE_IN_MS = 100
private const val FADE_OUT_MS = 300
