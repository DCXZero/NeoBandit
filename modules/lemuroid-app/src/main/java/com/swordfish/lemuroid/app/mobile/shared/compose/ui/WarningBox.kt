package com.swordfish.lemuroid.app.mobile.shared.compose.ui

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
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
 * NeoBandit: a warning on a dark red background (cheats, demanding settings). Fixed colors, not the
 * theme's error container: that one is too bright in dark mode and too pale in light mode.
 */
@Composable
fun WarningBox(
    text: String,
    modifier: Modifier = Modifier,
) {
    val dark = MaterialTheme.colorScheme.surface.luminance() < 0.5f
    // A deep, plain red in dark mode (a browner one looked orange).
    val background = if (dark) Color(0xFF680A16) else Color(0xFFEF9A92)
    val content = if (dark) Color(0xFFFFE3E6) else Color(0xFF3B0906)
    Surface(
        modifier = modifier.fillMaxWidth(),
        shape = RoundedCornerShape(12.dp),
        color = background,
        contentColor = content,
    ) {
        Row(modifier = Modifier.padding(12.dp), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Icon(Icons.Filled.WarningAmber, contentDescription = null, tint = content)
            Text(text = text, style = MaterialTheme.typography.bodyMedium, color = content)
        }
    }
}
