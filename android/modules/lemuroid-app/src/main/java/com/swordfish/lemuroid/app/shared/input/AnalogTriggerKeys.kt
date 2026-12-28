package com.swordfish.lemuroid.app.shared.input

import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import com.swordfish.lemuroid.app.shared.input.inputclass.getInputClass

/**
 * NeoBandit: turns analog triggers into L2/R2 button presses (pressed past halfway), so they go
 * through the same path as buttons: they can be remapped, recorded on the binding screens, and used
 * in shortcuts and with turbo.
 */
class AnalogTriggerKeys {
    private val pressed = mutableMapOf<Pair<Int, Int>, Boolean>()

    fun keyEvents(event: MotionEvent): List<KeyEvent> {
        val device = event.device ?: return emptyList()
        if (event.source and InputDevice.SOURCE_JOYSTICK != InputDevice.SOURCE_JOYSTICK) return emptyList()

        val values =
            device
                .getInputClass()
                .getAxesMap()
                .entries
                .filter { (axis, _) -> device.getMotionRange(axis, event.source) != null }
                .groupBy({ it.value }, { event.getAxisValue(it.key) })
                .mapValues { (_, axisValues) -> axisValues.max() }

        return values.mapNotNull { (keyCode, value) ->
            val down = value > PRESS_THRESHOLD
            val key = event.deviceId to keyCode
            val wasDown = pressed[key] ?: false
            if (down == wasDown) return@mapNotNull null
            pressed[key] = down
            KeyEvent(
                event.eventTime,
                event.eventTime,
                if (down) KeyEvent.ACTION_DOWN else KeyEvent.ACTION_UP,
                keyCode,
                0,
                0,
                event.deviceId,
                0,
                0,
                InputDevice.SOURCE_GAMEPAD,
            )
        }
    }

    /** Forgets the triggers' state (their releases went elsewhere, e.g. to the game menu). */
    fun reset() = pressed.clear()

    companion object {
        private const val PRESS_THRESHOLD = 0.5f
    }
}
