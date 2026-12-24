package com.swordfish.lemuroid.app.tv.compose

import android.view.InputDevice
import android.view.KeyEvent
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material.icons.filled.FilterNone
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.input.key.Key
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.tv.material3.Icon
import androidx.tv.material3.MaterialTheme
import androidx.tv.material3.Text
import com.swordfish.lemuroid.R

/** NeoBandit: whose buttons the hints show: of what was used last. */
internal enum class TVButtons { REMOTE, XBOX, PLAYSTATION, NINTENDO }

internal enum class TVButton { ACCEPT, BACK, OPTIONS, FAVORITE, VIEW, LEFT_SHOULDER, RIGHT_SHOULDER }

/** The buttons only gamepads have; A and B arrive as OK and Back too, which the pages use. */
internal val GAMEPAD_BUTTONS =
    setOf(Key.ButtonL1, Key.ButtonR1, Key.ButtonX, Key.ButtonY, Key.ButtonSelect)

/** Null when [event] tells nothing (the volume of the TV, a key made by an app). */
internal fun buttonsOf(event: KeyEvent): TVButtons? {
    val device = event.device ?: return null
    if (device.isVirtual) return null
    // Some remotes say they are gamepads too: only a gamepad has these.
    val gamepad =
        device.supportsSource(InputDevice.SOURCE_GAMEPAD) &&
            device.hasKeys(KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_BUTTON_X, KeyEvent.KEYCODE_BUTTON_L1).all { it }
    return when {
        !gamepad -> TVButtons.REMOTE
        device.vendorId == SONY -> TVButtons.PLAYSTATION
        device.vendorId == NINTENDO -> TVButtons.NINTENDO
        else -> TVButtons.XBOX
    }
}

private const val SONY = 0x054c
private const val NINTENDO = 0x057e

/** [button] as it's drawn on the remote or gamepad; nothing for what it doesn't have. */
@Composable
internal fun ButtonGlyph(
    buttons: TVButtons,
    button: TVButton,
) {
    if (buttons == TVButtons.REMOTE) {
        when (button) {
            TVButton.ACCEPT -> KeyGlyph("OK")
            TVButton.OPTIONS -> KeyGlyph(stringResource(R.string.tv_hold_ok))
            TVButton.BACK -> IconGlyph(Icons.AutoMirrored.Filled.ArrowBack)
            else -> Unit
        }
        return
    }
    when (button) {
        TVButton.ACCEPT -> {
            FaceGlyph(buttons, "A", "✕", "B", XBOX_GREEN)
        }

        TVButton.BACK -> {
            FaceGlyph(buttons, "B", "○", "A", XBOX_RED)
        }

        TVButton.OPTIONS -> {
            FaceGlyph(buttons, "X", "□", "Y", XBOX_BLUE)
        }

        TVButton.FAVORITE -> {
            FaceGlyph(buttons, "Y", "△", "X", XBOX_YELLOW)
        }

        TVButton.VIEW -> {
            if (buttons ==
                TVButtons.XBOX
            ) {
                IconGlyph(Icons.Filled.FilterNone)
            } else {
                KeyGlyph(textOf(buttons, "", "Share", "−"))
            }
        }

        TVButton.LEFT_SHOULDER -> {
            KeyGlyph(textOf(buttons, "LB", "L1", "L"))
        }

        TVButton.RIGHT_SHOULDER -> {
            KeyGlyph(textOf(buttons, "RB", "R1", "R"))
        }
    }
}

/** Android gives a Nintendo gamepad's buttons by their place, so its letters are the other way round. */
private fun textOf(
    buttons: TVButtons,
    xbox: String,
    playStation: String,
    nintendo: String,
) = when (buttons) {
    TVButtons.PLAYSTATION -> playStation
    TVButtons.NINTENDO -> nintendo
    else -> xbox
}

@Composable
private fun FaceGlyph(
    buttons: TVButtons,
    xbox: String,
    playStation: String,
    nintendo: String,
    color: Color,
) {
    val colored = buttons == TVButtons.XBOX
    val content = MaterialTheme.colorScheme.onBackground
    Box(
        modifier = Modifier.size(22.dp).background(if (colored) color else content.copy(alpha = 0.16f), CircleShape),
        contentAlignment = Alignment.Center,
    ) {
        Text(
            textOf(buttons, xbox, playStation, nintendo),
            // The shapes of PlayStation are smaller than letters in fonts.
            fontSize = if (buttons == TVButtons.PLAYSTATION) 14.sp else 12.sp,
            lineHeight = 14.sp,
            fontWeight = FontWeight.Bold,
            color = if (colored) Color.White else content,
        )
    }
}

@Composable
private fun KeyGlyph(text: String) {
    val content = MaterialTheme.colorScheme.onBackground
    Box(
        modifier =
            Modifier
                .heightIn(min = 22.dp)
                .background(content.copy(alpha = 0.16f), RoundedCornerShape(6.dp))
                .padding(horizontal = 7.dp),
        contentAlignment = Alignment.Center,
    ) {
        Text(text, fontSize = 11.sp, lineHeight = 14.sp, fontWeight = FontWeight.Bold, color = content, maxLines = 1)
    }
}

@Composable
private fun IconGlyph(icon: ImageVector) {
    val content = MaterialTheme.colorScheme.onBackground
    Box(
        modifier = Modifier.size(22.dp).background(content.copy(alpha = 0.16f), RoundedCornerShape(6.dp)),
        contentAlignment = Alignment.Center,
    ) {
        Icon(icon, contentDescription = null, modifier = Modifier.size(14.dp), tint = content)
    }
}

private val XBOX_GREEN = Color(0xFF5F9E0A)
private val XBOX_RED = Color(0xFFD83B2B)
private val XBOX_BLUE = Color(0xFF1A86D9)
private val XBOX_YELLOW = Color(0xFFC98A00)
