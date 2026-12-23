package com.swordfish.touchinput.radial.layouts

import android.view.KeyEvent
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import com.swordfish.touchinput.radial.controls.LemuroidControlCross
import com.swordfish.touchinput.radial.controls.LemuroidSixButtons
import com.swordfish.touchinput.radial.controls.SixButton
import com.swordfish.touchinput.radial.layouts.shared.ComposeTouchLayouts
import com.swordfish.touchinput.radial.layouts.shared.SecondaryButtonSelect
import com.swordfish.touchinput.radial.layouts.shared.SecondaryButtonStart
import com.swordfish.touchinput.radial.settings.TouchControllerSettingsManager
import gg.padkit.PadKitScope
import gg.padkit.ids.Id

@Composable
fun PadKitScope.Genesis6Left(
    modifier: Modifier = Modifier,
    settings: TouchControllerSettingsManager.Settings,
) {
    BaseLayoutLeft(
        settings = settings,
        modifier = modifier,
        primaryDial = { LemuroidControlCross(id = Id.DiscreteDirection(ComposeTouchLayouts.MOTION_SOURCE_DPAD)) },
        secondaryDials = {
            SecondaryButtonSelect(position = 0)
            SecondaryButtonStart(position = 1)
        },
    )
}

@Composable
fun PadKitScope.Genesis6Right(
    modifier: Modifier = Modifier,
    settings: TouchControllerSettingsManager.Settings,
) {
    // NeoBandit: two rows of three, like a 6-button pad (punches on top, kicks below for arcade).
    BaseLayoutRight(
        settings = settings,
        modifier = modifier,
        primaryDial = {
            LemuroidSixButtons(
                top =
                    listOf(
                        SixButton(KeyEvent.KEYCODE_BUTTON_L1, "X"),
                        SixButton(KeyEvent.KEYCODE_BUTTON_X, "Y"),
                        SixButton(KeyEvent.KEYCODE_BUTTON_R1, "Z"),
                    ),
                bottom =
                    listOf(
                        SixButton(KeyEvent.KEYCODE_BUTTON_Y, "A"),
                        SixButton(KeyEvent.KEYCODE_BUTTON_B, "B"),
                        SixButton(KeyEvent.KEYCODE_BUTTON_A, "C"),
                    ),
                rotationInDegrees = -settings.rotation * TouchControllerSettingsManager.MAX_ROTATION,
            )
        },
        secondaryDials = {
        },
    )
}
