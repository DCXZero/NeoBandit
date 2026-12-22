package com.swordfish.touchinput.radial

import androidx.compose.runtime.compositionLocalOf
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.DefaultShadowColor
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp

/**
 * Lemuroid-S: the colours of what Compose draws in the touch controls' style (the menu button filling up
 * in the middle of the game). The controls themselves: lemuroidClassic() in touch/skin.cpp.
 */
class LemuroidPadTheme {
    private fun gray(
        luminosity: Float,
        opacity: Float,
    ): Color = Color(luminosity, luminosity, luminosity, opacity)

    val foregroundPadding: Dp = 8.dp

    private val icons = gray(0.0f, 0.50f)
    private val iconsPressed = gray(1.0f, 0.50f)

    private val level3Fill = gray(1.0f, 0.50f)
    private val level3FillPressed = gray(0.0f, 0.50f)
    val level3Shadow = DefaultShadowColor.copy(0.05f)
    val level3ShadowWidth = 4.dp

    // Lemuroid-S: dark, see-through backgrounds behind the controls (Lemuroid used white at 10%),
    // so the light buttons stand out over bright and dark games alike.
    val level1Fill = gray(0.08f, 0.45f)
    val level1Shadow = DefaultShadowColor.copy(0.10f)
    val level1ShadowWidth = 4.dp

    fun foregroundFill(pressed: Boolean): Color =
        if (pressed) {
            level3FillPressed
        } else {
            level3Fill
        }

    fun icons(pressed: Boolean): Color =
        if (pressed) {
            iconsPressed
        } else {
            icons
        }
}

val LocalLemuroidPadTheme =
    compositionLocalOf<LemuroidPadTheme> {
        error("LemuroidPadTheme is missing")
    }
