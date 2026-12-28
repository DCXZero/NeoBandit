package com.swordfish.touchinput.radial.sensors

import com.swordfish.touchinput.nativelib.NativeTouch
import com.swordfish.touchinput.radial.TouchButtons
import java.io.Serializable

val TILT_CONFIGURATION_DISABLED = TiltConfiguration.Disabled
val TILT_CONFIGURATION_CROSS = TiltConfiguration.Cross
val TILT_CONFIGURATION_ANALOG_LEFT = TiltConfiguration.Analog(TiltState.STICK_LEFT)
val TILT_CONFIGURATION_ANALOG_RIGHT = TiltConfiguration.Analog(TiltState.STICK_RIGHT)
val TILT_CONFIGURATION_L_R = TiltConfiguration.ButtonPair(TouchButtons.L1, TouchButtons.R1)
val TILT_CONFIGURATION_L1_R1 = TiltConfiguration.ButtonPair(TouchButtons.L1, TouchButtons.R1, numbered = true)
val TILT_CONFIGURATION_L2_R2 = TiltConfiguration.ButtonPair(TouchButtons.L2, TouchButtons.R2)

/** What the tilt plays on the controls right now. */
data class TiltState(
    /** A bit per button (see TouchButtons). */
    val buttons: Int = 0,
    val dpad: Boolean = false,
    /** [STICK_LEFT], [STICK_RIGHT], or 0: none. */
    val stick: Int = 0,
    /** -1..1, y up. */
    val x: Float = 0f,
    val y: Float = 0f,
) {
    companion object {
        const val STICK_LEFT = 1
        const val STICK_RIGHT = 2
    }
}

sealed interface TiltConfiguration : Serializable {
    fun process(values: FloatArray): TiltState

    data object Disabled : TiltConfiguration {
        private fun readResolve(): Any = Disabled

        override fun process(values: FloatArray) = TiltState()
    }

    data object Cross : TiltConfiguration {
        private fun readResolve(): Any = Cross

        override fun process(values: FloatArray): TiltState {
            val tilt = NativeTouch.tiltControls(values[0], values[1])
            return TiltState(dpad = true, x = tilt.crossX.toFloat(), y = tilt.crossY.toFloat())
        }
    }

    data class Analog(
        val stick: Int,
    ) : TiltConfiguration {
        override fun process(values: FloatArray): TiltState {
            val tilt = NativeTouch.tiltControls(values[0], values[1])
            return TiltState(stick = stick, x = tilt.stickX, y = tilt.stickY)
        }
    }

    data class ButtonPair(
        val leftButton: Int,
        val rightButton: Int,
        // Only tells "L/R" and "L1/R1" apart in the menu (same buttons, named after the console).
        val numbered: Boolean = false,
    ) : TiltConfiguration {
        override fun process(values: FloatArray): TiltState {
            val tilt = NativeTouch.tiltControls(values[0], values[1])
            val left = if (tilt.left) TouchButtons.mask(leftButton) else 0
            val right = if (tilt.right) TouchButtons.mask(rightButton) else 0
            return TiltState(buttons = left or right)
        }
    }
}
