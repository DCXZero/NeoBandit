package com.swordfish.lemuroid.app.shared.input

import android.view.KeyEvent

/**
 * Lemuroid-S: libretro's RetroPad button ids (RETRO_DEVICE_ID_JOYPAD_*, used by the shared C++ rules)
 * as the Android key codes LibretroDroid reads, and back.
 */
object RetroPadKeys {
    private val KEY_CODES =
        intArrayOf(
            KeyEvent.KEYCODE_BUTTON_B,
            KeyEvent.KEYCODE_BUTTON_Y,
            KeyEvent.KEYCODE_BUTTON_SELECT,
            KeyEvent.KEYCODE_BUTTON_START,
            KeyEvent.KEYCODE_DPAD_UP,
            KeyEvent.KEYCODE_DPAD_DOWN,
            KeyEvent.KEYCODE_DPAD_LEFT,
            KeyEvent.KEYCODE_DPAD_RIGHT,
            KeyEvent.KEYCODE_BUTTON_A,
            KeyEvent.KEYCODE_BUTTON_X,
            KeyEvent.KEYCODE_BUTTON_L1,
            KeyEvent.KEYCODE_BUTTON_R1,
            KeyEvent.KEYCODE_BUTTON_L2,
            KeyEvent.KEYCODE_BUTTON_R2,
            KeyEvent.KEYCODE_BUTTON_THUMBL,
            KeyEvent.KEYCODE_BUTTON_THUMBR,
        )

    /** The key code of RetroPad button [id], or null if it isn't one. */
    fun keyCode(id: Int): Int? = KEY_CODES.getOrNull(id)

    /** The RetroPad button of [keyCode], or null if it isn't one. */
    fun retroId(keyCode: Int): Int? = KEY_CODES.indexOf(keyCode).takeIf { it >= 0 }
}
