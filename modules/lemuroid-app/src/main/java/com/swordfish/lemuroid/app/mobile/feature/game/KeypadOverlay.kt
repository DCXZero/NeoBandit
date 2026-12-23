package com.swordfish.lemuroid.app.mobile.feature.game

import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Rect
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.boundsInRoot
import androidx.compose.ui.layout.layout
import androidx.compose.ui.layout.onGloballyPositioned
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.swordfish.lemuroid.app.shared.game.viewmodel.GameViewModelKeypad
import com.swordfish.touchinput.radial.LemuroidPadTheme
import kotlin.math.roundToInt

/**
 * NeoBandit: the number keypad (ColecoVision, Intellivision, Atari 5200), over the middle of the
 * game picture ([viewport], in root coordinates). Only the keys take touches: the rest of the screen
 * still goes to the touch controls.
 */
@Composable
fun KeypadOverlay(
    keys: List<GameViewModelKeypad.Key>,
    viewport: Rect?,
    onKey: (GameViewModelKeypad.Key, Boolean) -> Unit,
) {
    var origin by remember { mutableStateOf(Offset.Zero) }
    val theme = remember { LemuroidPadTheme() }
    Box(modifier = Modifier.fillMaxSize().onGloballyPositioned { origin = it.boundsInRoot().topLeft }) {
        if (viewport == null) return@Box
        Column(
            modifier =
                Modifier
                    .layout { measurable, constraints ->
                        val placeable = measurable.measure(constraints.copy(minWidth = 0, minHeight = 0))
                        layout(constraints.maxWidth, constraints.maxHeight) {
                            val x = viewport.center.x - origin.x - placeable.width / 2f
                            val y = viewport.center.y - origin.y - placeable.height / 2f
                            placeable.place(x.roundToInt(), y.roundToInt())
                        }
                    }.background(theme.level1Fill, RoundedCornerShape(KEY_SIZE / 2 + PANEL_PADDING))
                    .padding(PANEL_PADDING),
            verticalArrangement = Arrangement.spacedBy(KEY_SPACING),
        ) {
            keys.chunked(3).forEach { row ->
                Row(horizontalArrangement = Arrangement.spacedBy(KEY_SPACING)) {
                    row.forEach { key -> KeypadKey(key, theme, onKey) }
                }
            }
        }
    }
}

@Composable
private fun KeypadKey(
    key: GameViewModelKeypad.Key,
    theme: LemuroidPadTheme,
    onKey: (GameViewModelKeypad.Key, Boolean) -> Unit,
) {
    var pressed by remember { mutableStateOf(false) }
    Box(
        modifier =
            Modifier
                .size(KEY_SIZE)
                .background(theme.foregroundFill(pressed), CircleShape)
                .pointerInput(key) {
                    awaitEachGesture {
                        awaitFirstDown().consume()
                        pressed = true
                        onKey(key, true)
                        try {
                            // Held until every finger on it is up (or the gesture is cancelled).
                            do {
                                val event = awaitPointerEvent()
                                event.changes.forEach { it.consume() }
                            } while (event.changes.any { it.pressed })
                        } finally {
                            pressed = false
                            onKey(key, false)
                        }
                    }
                },
        contentAlignment = Alignment.Center,
    ) {
        Text(
            text = key.label,
            color = theme.icons(pressed),
            fontSize = if (key.label.length > 1) 13.sp else 20.sp,
            fontWeight = FontWeight.Bold,
        )
    }
}

private val KEY_SIZE = 44.dp
private val KEY_SPACING = 8.dp
private val PANEL_PADDING = 8.dp
