package com.swordfish.lemuroid.app.mobile.shared.compose.ui

import androidx.annotation.DrawableRes
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.luminance
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R

/**
 * NeoBandit: a warning on red (cheats, saves that may be lost). Fixed colors, Tailwind CSS's reds, not the
 * theme's error container. The same as on the desktop (warningColors() in theme.cpp).
 */
@Composable
fun WarningBox(
    text: String,
    modifier: Modifier = Modifier,
) = NoticeBox(text, R.drawable.ic_warning, if (isDark()) WARNING_ON_DARK else WARNING_ON_LIGHT, modifier)

/** NeoBandit: something to know, with nothing to lose (slower games, applies later): on Tailwind CSS's yellows. */
@Composable
fun CautionBox(
    text: String,
    modifier: Modifier = Modifier,
) = NoticeBox(text, R.drawable.ic_caution, if (isDark()) CAUTION_ON_DARK else CAUTION_ON_LIGHT, modifier)

@Composable
private fun NoticeBox(
    text: String,
    @DrawableRes icon: Int,
    colors: NoticeColors,
    modifier: Modifier,
) {
    Surface(
        modifier = modifier.fillMaxWidth(),
        shape = MaterialTheme.shapes.medium,
        color = colors.background,
        contentColor = colors.content,
        border = BorderStroke(1.dp, colors.line),
    ) {
        Row(modifier = Modifier.padding(12.dp), horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Image(painterResource(icon), contentDescription = null, modifier = Modifier.size(24.dp))
            Text(text = text, style = MaterialTheme.typography.bodyMedium, color = colors.content)
        }
    }
}

@Composable
private fun isDark() = MaterialTheme.colorScheme.surface.luminance() < 0.5f

private class NoticeColors(
    val background: Color,
    val line: Color,
    val content: Color,
)

private val WARNING_ON_DARK = NoticeColors(Color(0xFF450A0A), Color(0xFF7F1D1D), Color(0xFFFECACA))
private val WARNING_ON_LIGHT = NoticeColors(Color(0xFFFEF2F2), Color(0xFFFECACA), Color(0xFF991B1B))
private val CAUTION_ON_DARK = NoticeColors(Color(0xFF422006), Color(0xFF713F12), Color(0xFFFEF08A))
private val CAUTION_ON_LIGHT = NoticeColors(Color(0xFFFEFCE8), Color(0xFFFEF08A), Color(0xFF854D0E))
