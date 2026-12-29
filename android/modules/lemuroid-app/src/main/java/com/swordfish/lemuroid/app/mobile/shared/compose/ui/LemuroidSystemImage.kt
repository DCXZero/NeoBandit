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
import androidx.compose.ui.graphics.drawscope.scale
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.graphics.luminance
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import com.swordfish.lemuroid.app.shared.systems.MetaSystemInfo

/**
 * NeoBandit: the system's icon (RetroArch's Retrosystem theme, in colour) on a neutral tile that
 * follows the theme, with a soft light of the app's colour from the top (part of the Background tint).
 */
@Composable
fun LemuroidSystemImage(system: MetaSystemInfo) {
    val tile = MaterialTheme.colorScheme.surfaceContainerHighest
    val tint = LocalTintColor.current
    val light = tint.copy(alpha = if (tile.luminance() > 0.5f) TOP_LIGHT_LIGHT else TOP_LIGHT_DARK)
    val lit = LocalBackgroundTint.current
    Box(
        modifier =
            Modifier
                .fillMaxWidth()
                .aspectRatio(1.0f)
                // The light is wider than the tile: not over the card's text.
                .clipToBounds()
                .drawBehind {
                    drawRect(tile)
                    if (!lit) return@drawBehind
                    val top = Offset(size.width / 2, 0f)
                    val reach = size.width * 0.9f
                    scale(scaleX = 1f, scaleY = size.height * 0.6f / reach, pivot = top) {
                        drawCircle(Brush.radialGradient(listOf(light, light.copy(alpha = 0f)), top, reach), reach, top)
                    }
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

private const val ICON_SIZE = 0.78f
private const val ICON_LIFT = 0.05f
private const val TOP_LIGHT_DARK = 0.3f
private const val TOP_LIGHT_LIGHT = 0.25f
