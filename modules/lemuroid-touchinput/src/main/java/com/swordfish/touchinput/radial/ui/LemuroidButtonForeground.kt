package com.swordfish.touchinput.radial.ui

import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.material3.Icon
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.painterResource
import com.swordfish.touchinput.radial.LocalLemuroidPadTheme

@Composable
fun LemuroidButtonForeground(icon: Int) {
    val theme = LocalLemuroidPadTheme.current

    GlassSurface(
        modifier = Modifier.fillMaxSize().padding(theme.foregroundPadding),
        fillColor = theme.foregroundFill,
        shadowColor = theme.level3Shadow,
        shadowWidth = theme.level3ShadowWidth,
    ) {
        Icon(
            modifier = Modifier.size(maxWidth * ICON_SCALE, maxHeight * ICON_SCALE),
            painter = painterResource(icon),
            contentDescription = null,
            tint = theme.icons,
        )
    }
}

private const val ICON_SCALE = 0.5f
