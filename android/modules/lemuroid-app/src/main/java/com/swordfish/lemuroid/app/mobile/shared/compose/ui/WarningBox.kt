package com.swordfish.lemuroid.app.mobile.shared.compose.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.WarningAmber
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.luminance
import androidx.compose.ui.unit.dp

/**
 * NeoBandit: a warning on red (cheats, demanding settings). Fixed colors, Tailwind CSS's reds, not the
 * theme's error container. The same as on the desktop (warningColors() in theme.cpp).
 */
@Composable
fun WarningBox(
    text: String,
    modifier: Modifier = Modifier,
) {
    val dark = MaterialTheme.colorScheme.surface.luminance() < 0.5f
    val background = if (dark) Color(0xFF450A0A) else Color(0xFFFEF2F2)
    val line = if (dark) Color(0xFF7F1D1D) else Color(0xFFFECACA)
    val content = if (dark) Color(0xFFFECACA) else Color(0xFF991B1B)
    val icon = if (dark) Color(0xFFF87171) else Color(0xFFDC2626)
    Surface(
        modifier = modifier.fillMaxWidth(),
        shape = MaterialTheme.shapes.medium,
        color = background,
        contentColor = content,
        border = BorderStroke(1.dp, line),
    ) {
        Row(modifier = Modifier.padding(12.dp), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Icon(Icons.Filled.WarningAmber, contentDescription = null, tint = icon)
            Text(text = text, style = MaterialTheme.typography.bodyMedium, color = content)
        }
    }
}
