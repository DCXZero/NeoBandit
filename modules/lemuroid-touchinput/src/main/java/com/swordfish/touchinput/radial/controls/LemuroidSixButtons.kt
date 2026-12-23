package com.swordfish.touchinput.radial.controls

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.State
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.CompositingStrategy
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import com.swordfish.touchinput.radial.LocalLemuroidPadTheme
import com.swordfish.touchinput.radial.ui.LemuroidButtonForeground
import gg.padkit.PadKitScope
import gg.padkit.anchors.Anchor
import gg.padkit.ids.Id
import kotlinx.collections.immutable.persistentSetOf
import kotlinx.collections.immutable.toPersistentList
import kotlinx.collections.immutable.toPersistentMap
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.sin

/** NeoBandit: one of the six buttons: its key code and label. */
data class SixButton(
    val keyCode: Int,
    val label: String? = null,
)

/**
 * NeoBandit: six face buttons laid out like a 6-button pad: two rows of three ([top] and
 * [bottom], left to right), rising slightly to the right, each row on its own capsule background.
 * The buttons are as big as the four face buttons of other pads.
 */
@Composable
fun PadKitScope.LemuroidSixButtons(
    top: List<SixButton>,
    bottom: List<SixButton>,
    rotationInDegrees: Float,
) {
    val geometry = remember(rotationInDegrees) { SixButtonsGeometry(rotationInDegrees) }
    val buttons = top + bottom
    val anchors =
        remember(buttons, geometry) {
            buttons
                .mapIndexed { index, button ->
                    Anchor(
                        geometry.anchorPositions[index],
                        persistentSetOf(Id.Key(button.keyCode)),
                        geometry.buttonSize,
                    )
                }.toPersistentList()
        }
    val foregrounds =
        remember(buttons) {
            buttons
                .associate { button ->
                    Id.Key(button.keyCode) to @Composable { pressed: State<Boolean> ->
                        LemuroidButtonForeground(pressed = pressed, label = button.label)
                    }
                }.toPersistentMap()
        }
    LemuroidControlFaceButtons(
        primaryAnchors = anchors,
        background = { SixButtonsBackground(geometry) },
        idsForegrounds = foregrounds,
    )
}

internal class SixButtonsGeometry(
    rotationInDegrees: Float,
) {
    private val rawCenters: List<Offset> =
        (
            listOf(-1, 0, 1).map { Offset(it * SPACING, -ROW_OFFSET - it * RISE) } +
                listOf(-1, 0, 1).map { Offset(it * SPACING, ROW_OFFSET - it * RISE) }
        ).map { it.rotate(rotationInDegrees) }

    /**
     * Rotated (Edit controls), the grid's corners reach further out: then the whole grid, buttons
     * included, is scaled down so it still fits inside the control.
     */
    private val fit: Float =
        rawCenters
            .maxOf { maxOf(kotlin.math.abs(it.x), kotlin.math.abs(it.y)) + BUTTON_SIZE / 2f }
            .let { extent -> if (extent > 0.5f) 0.5f / extent else 1f }

    /** Diameter of each button, as a fraction of the control. */
    val buttonSize: Float = BUTTON_SIZE * fit

    /** Button centers (top row, then bottom row), as fractions of the control from its center. */
    val rotatedCenters: List<Offset> = rawCenters.map { it * fit }

    /** padkit's anchor positions: the center offset divided by the distance it can move. */
    val anchorPositions: List<Offset> = rotatedCenters.map { it / ((1f - buttonSize) / 2f) }

    private fun Offset.rotate(degrees: Float): Offset {
        val radians = degrees * PI.toFloat() / 180f
        return Offset(x * cos(radians) - y * sin(radians), x * sin(radians) + y * cos(radians))
    }

    companion object {
        private const val BUTTON_SIZE = 0.32f
        private const val SPACING = 0.335f
        private const val ROW_OFFSET = 0.185f
        private const val RISE = 0.05f
    }
}

@Composable
private fun SixButtonsBackground(geometry: SixButtonsGeometry) {
    val theme = LocalLemuroidPadTheme.current
    Box(modifier = Modifier.fillMaxSize()) {
        SixButtonsShape(geometry, theme.level1Shadow, theme.level1ShadowWidth)
        SixButtonsShape(geometry, theme.level1Fill, 0.dp)
    }
}

/** Two capsules, one behind each row, drawn opaque on one layer that gets the colour's alpha once. */
@Composable
private fun SixButtonsShape(
    geometry: SixButtonsGeometry,
    color: Color,
    extra: Dp,
) {
    Canvas(
        modifier =
            Modifier
                .fillMaxSize()
                .graphicsLayer {
                    alpha = color.alpha
                    compositingStrategy = CompositingStrategy.Offscreen
                },
    ) {
        val opaque = color.copy(alpha = 1f)
        val side = size.minDimension
        val center = Offset(size.width / 2f, size.height / 2f)
        val points = geometry.rotatedCenters.map { center + it * side }
        val width = geometry.buttonSize * side + extra.toPx() * 2f
        drawLine(opaque, points[0], points[2], strokeWidth = width, cap = StrokeCap.Round)
        drawLine(opaque, points[3], points[5], strokeWidth = width, cap = StrokeCap.Round)
    }
}
