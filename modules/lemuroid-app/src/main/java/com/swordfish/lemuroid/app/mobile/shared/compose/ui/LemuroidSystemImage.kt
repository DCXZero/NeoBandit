package com.swordfish.lemuroid.app.mobile.shared.compose.ui

import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.material3.MaterialTheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clipToBounds
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.scale
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.graphics.luminance
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import com.swordfish.lemuroid.app.shared.systems.MetaSystemInfo

/**
 * NeoBandit: the system's icon (RetroArch's Retrosystem theme, in colour) on a neutral tile that
 * follows the theme, with a soft light of the accent colour from the top (blue, like the page's
 * corner lights; the wallpaper's with wallpaper colors; none on pure black).
 */
@Composable
fun LemuroidSystemImage(system: MetaSystemInfo) {
    val colors = MaterialTheme.colorScheme
    val tile = colors.surfaceContainerHigh
    val light = tile.luminance() > 0.5f
    // The top light has the theme's accent colour, like the page's corner lights (the wallpaper's
    // with wallpaper colors). Pure black stays black: no top light.
    val wallpaper = LocalWallpaperColors.current
    val topLight = if (wallpaper && !light) colors.primary else colors.primaryContainer
    val topLightAlpha =
        when {
            LocalPureBlack.current -> 0f
            light -> TOP_LIGHT_LIGHT
            wallpaper -> TOP_LIGHT_WALLPAPER_DARK
            else -> TOP_LIGHT_DARK
        }
    Box(
        modifier =
            Modifier
                .fillMaxWidth()
                .aspectRatio(1.0f)
                // The lights are wider than the tile: keep them inside (not over the card's text).
                .clipToBounds()
                .drawBehind {
                    drawRect(tile)
                    // Light from the top.
                    ellipseGlow(
                        topLight,
                        topLightAlpha,
                        Offset(size.width / 2f, 0f),
                        size.width * 0.9f,
                        size.height * 0.6f,
                    )
                },
        contentAlignment = Alignment.Center,
    ) {
        Image(
            modifier =
                Modifier
                    .fillMaxSize(ICON_SIZE)
                    // Lifted a little, toward the light.
                    .graphicsLayer { translationY = -size.height * ICON_LIFT },
            painter = painterResource(id = system.metaSystem.imageResId),
            contentDescription = stringResource(id = system.metaSystem.titleResId),
            contentScale = ContentScale.Fit,
        )
    }
}

/** A radial glow of [color], fading out from [center] over an ellipse of the given radii. */
private fun DrawScope.ellipseGlow(
    color: Color,
    alpha: Float,
    center: Offset,
    radiusX: Float,
    radiusY: Float,
) {
    scale(scaleX = 1f, scaleY = radiusY / radiusX, pivot = center) {
        drawCircle(
            brush = Brush.radialGradient(listOf(color.copy(alpha = alpha), color.copy(alpha = 0f)), center, radiusX),
            radius = radiusX,
            center = center,
        )
    }
}

private const val ICON_SIZE = 0.78f
private const val ICON_LIFT = 0.05f
private const val TOP_LIGHT_DARK = 0.55f
private const val TOP_LIGHT_LIGHT = 0.9f
private const val TOP_LIGHT_WALLPAPER_DARK = 0.3f
