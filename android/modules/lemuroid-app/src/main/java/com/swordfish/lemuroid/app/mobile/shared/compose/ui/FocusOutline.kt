package com.swordfish.lemuroid.app.mobile.shared.compose.ui

import androidx.compose.foundation.border
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.MaterialTheme
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.composed
import androidx.compose.ui.focus.onFocusChanged
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.unit.dp

/**
 * NeoBandit: a clear outline around a button while it has the focus, so it can be followed with a
 * TV remote or a controller's D-pad (Material's own focus tint is barely visible). Put it before the
 * button's other modifiers; buttons are pill-shaped.
 */
fun Modifier.focusOutline(): Modifier =
    composed {
        var focused by remember { mutableStateOf(false) }
        val color = MaterialTheme.colorScheme.onSurface
        onFocusChanged { focused = it.isFocused || it.hasFocus }
            .border(3.dp, if (focused) color else Color.Transparent, RoundedCornerShape(percent = 50))
    }
