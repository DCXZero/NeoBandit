package com.swordfish.lemuroid.app.shared.game.viewmodel

import android.view.KeyEvent
import com.swordfish.lemuroid.app.shared.input.RetroPadKeys
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.nativelib.NativeInput
import com.swordfish.libretrodroid.GLRetroView
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow

/**
 * Lemuroid-S: the number keypad of the ColecoVision, Intellivision and Atari 5200 controllers. The
 * keypad button next to the menu shows and hides it over the game. Each core takes the keys its own
 * way (see keypad.cpp in the shared C++); they're sent as they are, whatever the game's button remaps.
 */
class GameViewModelKeypad(
    private val retroGameView: GameViewModelRetroGameView,
    coreID: CoreID,
) : AutoCloseable {
    sealed interface Action {
        /** A RetroPad button (an Android key code), pressed while the key is. */
        data class Button(
            val keyCode: Int,
        ) : Action

        /** A stick pushed to ([x], [y]) while the key is pressed (libretro directions: y down). */
        data class Stick(
            val source: Int,
            val x: Float,
            val y: Float,
        ) : Action

        /** A key of the core's keyboard (a libretro key code, which is the ASCII value here). */
        data class Keyboard(
            val keyCode: Int,
        ) : Action
    }

    data class Key(
        val label: String,
        val action: Action,
    )

    /** The 12 keys, in rows of 3 (1 2 3 / 4 5 6 / 7 8 9 / bottom row), or null: no keypad. */
    val keys: List<Key>? = keysFor(coreID)

    /** Where the stick keys put each stick (shared C++ rules). */
    private val sticks = NativeInput.KeypadSticks(coreID.name)

    private val shownState = MutableStateFlow(false)
    val shown: StateFlow<Boolean> = shownState

    fun toggle() {
        if (keys != null) shownState.value = !shownState.value
    }

    fun onKey(
        key: Key,
        pressed: Boolean,
    ) {
        val view = retroGameView.retroGameView ?: return
        when (val action = key.action) {
            is Action.Button -> {
                view.sendRawKeyEvent(if (pressed) KeyEvent.ACTION_DOWN else KeyEvent.ACTION_UP, action.keyCode)
            }

            is Action.Stick -> {
                val (x, y) = sticks.onKey(keys?.indexOf(key) ?: return, pressed)
                view.sendMotionEvent(action.source, x, y)
            }

            is Action.Keyboard -> {
                view.sendKeyboardEvent(pressed, action.keyCode)
            }
        }
    }

    override fun close() = sticks.close()

    companion object {
        /** The keypad of [coreID] (see native/shared/src/input/keypad.cpp), or null: none. */
        fun keysFor(coreID: CoreID): List<Key>? =
            NativeInput.keypadFor(coreID.name)?.map { key ->
                val action =
                    when (key.kind) {
                        NativeInput.KeypadKey.Kind.BUTTON -> {
                            Action.Button(RetroPadKeys.keyCode(key.code)!!)
                        }

                        NativeInput.KeypadKey.Kind.STICK -> {
                            val source =
                                if (key.code == NativeInput.STICK_LEFT) {
                                    GLRetroView.MOTION_SOURCE_ANALOG_LEFT
                                } else {
                                    GLRetroView.MOTION_SOURCE_ANALOG_RIGHT
                                }
                            Action.Stick(source, key.x, key.y)
                        }

                        NativeInput.KeypadKey.Kind.KEYBOARD -> {
                            Action.Keyboard(key.code)
                        }
                    }
                Key(key.label, action)
            }
    }
}
