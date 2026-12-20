package com.swordfish.touchinput.radial.sensors

import android.view.KeyEvent
import androidx.compose.ui.geometry.Offset
import com.swordfish.touchinput.nativelib.NativeTouch
import gg.padkit.ids.Id
import gg.padkit.inputstate.InputState
import java.io.Serializable

val TILT_CONFIGURATION_DISABLED = TiltConfiguration.Disabled
val TILT_CONFIGURATION_CROSS = TiltConfiguration.Cross(0)
val TILT_CONFIGURATION_ANALOG_LEFT = TiltConfiguration.Analog(1)
val TILT_CONFIGURATION_ANALOG_RIGHT = TiltConfiguration.Analog(2)
val TILT_CONFIGURATION_L_R = TiltConfiguration.ButtonPair(KeyEvent.KEYCODE_BUTTON_L1, KeyEvent.KEYCODE_BUTTON_R1)
val TILT_CONFIGURATION_L1_R1 =
    TiltConfiguration.ButtonPair(KeyEvent.KEYCODE_BUTTON_L1, KeyEvent.KEYCODE_BUTTON_R1, numbered = true)
val TILT_CONFIGURATION_L2_R2 = TiltConfiguration.ButtonPair(KeyEvent.KEYCODE_BUTTON_L2, KeyEvent.KEYCODE_BUTTON_R2)

sealed interface TiltConfiguration : Serializable {
    fun process(values: FloatArray): InputState

    fun controlIds(): Set<Id>

    data object Disabled : TiltConfiguration {
        override fun process(values: FloatArray): InputState = InputState()

        override fun controlIds(): Set<Id> = emptySet()
    }

    data class Cross(
        val directionId: Int,
    ) : TiltConfiguration {
        override fun process(values: FloatArray): InputState {
            val tilt = NativeTouch.tiltControls(values[0], values[1])
            val offset = Offset(tilt.crossX.toFloat(), tilt.crossY.toFloat())
            return InputState().setDiscreteDirection(Id.DiscreteDirection(directionId), offset)
        }

        override fun controlIds(): Set<Id> = setOf(Id.DiscreteDirection(directionId))
    }

    data class Analog(
        val directionId: Int,
    ) : TiltConfiguration {
        override fun process(values: FloatArray): InputState {
            val tilt = NativeTouch.tiltControls(values[0], values[1])
            val offset = Offset(tilt.stickX, tilt.stickY)
            return InputState().setContinuousDirection(Id.ContinuousDirection(directionId), offset)
        }

        override fun controlIds(): Set<Id> = setOf(Id.ContinuousDirection(directionId))
    }

    data class ButtonPair(
        val leftButtonId: Int,
        val rightButtonId: Int,
        // Only tells "L/R" and "L1/R1" apart in the menu (same buttons, named after the console).
        val numbered: Boolean = false,
    ) : TiltConfiguration {
        override fun process(values: FloatArray): InputState {
            val tilt = NativeTouch.tiltControls(values[0], values[1])
            return InputState()
                .setDigitalKey(Id.Key(leftButtonId), tilt.left)
                .setDigitalKey(Id.Key(rightButtonId), tilt.right)
        }

        override fun controlIds(): Set<Id> = setOf(Id.Key(leftButtonId), Id.Key(rightButtonId))
    }
}
