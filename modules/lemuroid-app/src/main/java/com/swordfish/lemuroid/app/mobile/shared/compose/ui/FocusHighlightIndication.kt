package com.swordfish.lemuroid.app.mobile.shared.compose.ui

import androidx.compose.foundation.IndicationNodeFactory
import androidx.compose.foundation.interaction.FocusInteraction
import androidx.compose.foundation.interaction.InteractionSource
import androidx.compose.material3.ripple
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.ContentDrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.node.DelegatableNode
import androidx.compose.ui.node.DelegatingNode
import androidx.compose.ui.node.DrawModifierNode
import androidx.compose.ui.node.invalidateDraw
import kotlinx.coroutines.launch

/**
 * NeoBandit: on TVs, every clickable row and tile draws a tinted background and an outline in the
 * theme colour while it has the focus, so the D-pad position is easy to follow (Material's own focus
 * tint is barely visible on a TV). Touch feedback stays the normal ripple.
 */
data class FocusHighlightIndication(
    val color: Color,
) : IndicationNodeFactory {
    override fun create(interactionSource: InteractionSource): DelegatableNode =
        FocusHighlightNode(interactionSource, color)
}

private class FocusHighlightNode(
    private val interactionSource: InteractionSource,
    private val color: Color,
) : DelegatingNode(),
    DrawModifierNode {
    private var focusCount = 0

    init {
        delegate(ripple().create(interactionSource))
    }

    override fun onAttach() {
        coroutineScope.launch {
            interactionSource.interactions.collect { interaction ->
                when (interaction) {
                    is FocusInteraction.Focus -> focusCount++
                    is FocusInteraction.Unfocus -> focusCount = (focusCount - 1).coerceAtLeast(0)
                    else -> return@collect
                }
                invalidateDraw()
            }
        }
    }

    override fun ContentDrawScope.draw() {
        drawContent()
        if (focusCount == 0) return
        // Drawn a little inside the row, so a card's rounded corners don't cut it and it stays clear
        // of the row's icons and texts.
        val stroke = STROKE_DP * density
        val insetX = INSET_X_DP * density + stroke / 2
        val insetY = INSET_Y_DP * density + stroke / 2
        val width = size.width - 2 * insetX
        val height = size.height - 2 * insetY
        if (width <= 0f || height <= 0f) return
        val radius = CornerRadius(RADIUS_DP * density)
        val topLeft =
            androidx.compose.ui.geometry
                .Offset(insetX, insetY)
        val box =
            androidx.compose.ui.geometry
                .Size(width, height)
        drawRoundRect(color.copy(alpha = FILL_ALPHA), topLeft = topLeft, size = box, cornerRadius = radius)
        drawRoundRect(color, topLeft = topLeft, size = box, cornerRadius = radius, style = Stroke(stroke))
    }
}

private const val STROKE_DP = 3f
private const val INSET_X_DP = 4f
private const val INSET_Y_DP = 2f
private const val RADIUS_DP = 12f
private const val FILL_ALPHA = 0.16f
