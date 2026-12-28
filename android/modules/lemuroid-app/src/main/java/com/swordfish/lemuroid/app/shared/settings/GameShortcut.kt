package com.swordfish.lemuroid.app.shared.settings

import android.content.Context
import android.view.InputDevice
import android.view.KeyEvent
import androidx.annotation.StringRes
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.shared.input.InputKey

data class GameShortcut(
    val type: GameShortcutType,
    val keys: Set<Int>,
) {
    val name: String = keys.joinToString(" + ") { InputKey(it).displayName() }

    companion object {
        fun getDefault(
            inputDevice: InputDevice,
            type: GameShortcutType,
        ): GameShortcut? {
            if (type != GameShortcutType.MENU) return null
            return if (inputDevice.hasKeys(KeyEvent.KEYCODE_BUTTON_THUMBL, KeyEvent.KEYCODE_BUTTON_THUMBR).all { it }) {
                GameShortcut(keys = setOf(KeyEvent.KEYCODE_BUTTON_THUMBL, KeyEvent.KEYCODE_BUTTON_THUMBR), type = type)
            } else if (inputDevice.hasKeys(KeyEvent.KEYCODE_BUTTON_SELECT, KeyEvent.KEYCODE_BUTTON_START).all { it }) {
                GameShortcut(keys = setOf(KeyEvent.KEYCODE_BUTTON_SELECT, KeyEvent.KEYCODE_BUTTON_START), type = type)
            } else {
                null
            }
        }
    }
}

enum class GameShortcutType(
    @StringRes private val titleId: Int,
) {
    MENU(R.string.shortcut_menu),
    QUICK_LOAD(R.string.shortcut_quick_load),
    QUICK_SAVE(R.string.shortcut_quick_save),
    TOGGLE_FAST_FORWARD(R.string.shortcut_fast_forward),
    TURBO(R.string.shortcut_turbo),
    ;

    /** NeoBandit: translated name (was the English enum name). */
    fun displayName(context: Context): String = context.getString(titleId)
}
