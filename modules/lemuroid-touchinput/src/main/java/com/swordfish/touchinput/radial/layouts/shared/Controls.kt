package com.swordfish.touchinput.radial.layouts.shared

import android.content.res.Configuration
import android.view.KeyEvent
import androidx.compose.foundation.layout.offset
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.unit.IntOffset
import com.swordfish.touchinput.controller.R
import com.swordfish.touchinput.radial.LocalFastForwardActive
import com.swordfish.touchinput.radial.LocalFastForwardButtonEnabled
import com.swordfish.touchinput.radial.LocalKeypadButtonEnabled
import com.swordfish.touchinput.radial.LocalKeypadShown
import com.swordfish.touchinput.radial.LocalTurboButtonEnabled
import com.swordfish.touchinput.radial.controls.LemuroidControlAnalog
import com.swordfish.touchinput.radial.controls.LemuroidControlButton
import com.swordfish.touchinput.radial.controls.LemuroidFunctionButton
import com.swordfish.touchinput.radial.layouts.LocalDialDropPx
import com.swordfish.touchinput.radial.layouts.SystemButtonScale
import gg.padkit.PadKitScope
import gg.padkit.ids.Id
import gg.padkit.layouts.radial.secondarydials.LayoutRadialSecondaryDialsScope

/**
 * NeoBandit: a dial let down into its free space (3DS, PSP) would take its Start/Select with it:
 * they're lifted back, level with the other side's. L and R keep following their dial.
 */
@Composable
private fun Modifier.systemButtonLift(): Modifier {
    val dropPx = LocalDialDropPx.current
    return if (dropPx == 0) this else offset { IntOffset(0, -dropPx) }
}

/**
 * NeoBandit: Select, Start and Coin sit at [position] around the dial: 0 the outer side of the top,
 * 1 straight above, 2 the inner side. In landscape the controls are beside the game: the inner side
 * reaches over the picture, so layouts with room on the outer side give a [landscapePosition] there:
 * 0 without shoulder buttons, 1 (next to L or R) with them. See SIZING.md.
 */

@Composable
private fun systemButtonPosition(
    position: Int,
    landscapePosition: Int?,
): Int {
    val landscape = LocalConfiguration.current.orientation == Configuration.ORIENTATION_LANDSCAPE
    return if (landscape && landscapePosition != null) landscapePosition else position
}

@Composable
context(padKit: PadKitScope)
fun LayoutRadialSecondaryDialsScope.SecondaryButtonSelect(
    position: Int = 0,
    landscapePosition: Int? = null,
) {
    val position = systemButtonPosition(position, landscapePosition)
    LemuroidControlButton(
        modifier = Modifier.radialPosition(120f - 30f * position).radialScale(SystemButtonScale).systemButtonLift(),
        id = Id.Key(KeyEvent.KEYCODE_BUTTON_SELECT),
        icon = R.drawable.button_select,
    )
}

@Composable
context(padKit: PadKitScope)
fun LayoutRadialSecondaryDialsScope.SecondaryButtonL1() {
    LemuroidControlButton(
        modifier = Modifier.radialPosition(90f),
        id = Id.Key(KeyEvent.KEYCODE_BUTTON_L1),
        label = "L1",
    )
}

@Composable
context(padKit: PadKitScope)
fun LayoutRadialSecondaryDialsScope.SecondaryButtonL2() {
    LemuroidControlButton(
        modifier = Modifier.radialPosition(120f),
        id = Id.Key(KeyEvent.KEYCODE_BUTTON_L2),
        label = "L2",
    )
}

@Composable
context(padKit: PadKitScope)
fun LayoutRadialSecondaryDialsScope.SecondaryButtonR1() {
    LemuroidControlButton(
        modifier = Modifier.radialPosition(90f),
        id = Id.Key(KeyEvent.KEYCODE_BUTTON_R1),
        label = "R1",
    )
}

@Composable
context(padKit: PadKitScope)
fun LayoutRadialSecondaryDialsScope.SecondaryButtonR2() {
    LemuroidControlButton(
        modifier = Modifier.radialPosition(60f),
        id = Id.Key(KeyEvent.KEYCODE_BUTTON_R2),
        label = "R2",
    )
}

@Composable
context(padKit: PadKitScope)
fun LayoutRadialSecondaryDialsScope.SecondaryButtonL() {
    LemuroidControlButton(
        modifier = Modifier.radialPosition(120f),
        id = Id.Key(KeyEvent.KEYCODE_BUTTON_L1),
        label = "L",
    )
}

@Composable
context(padKit: PadKitScope)
fun LayoutRadialSecondaryDialsScope.SecondaryButtonR() {
    LemuroidControlButton(
        modifier = Modifier.radialPosition(60f),
        id = Id.Key(KeyEvent.KEYCODE_BUTTON_R1),
        label = "R",
    )
}

@Composable
context(padKit: PadKitScope)
fun LayoutRadialSecondaryDialsScope.SecondaryButtonStart(
    position: Int = 0,
    landscapePosition: Int? = null,
) {
    val position = systemButtonPosition(position, landscapePosition)
    LemuroidControlButton(
        modifier = Modifier.radialPosition(60f + 30f * position).radialScale(SystemButtonScale).systemButtonLift(),
        id = Id.Key(KeyEvent.KEYCODE_BUTTON_START),
        icon = R.drawable.button_start,
    )
}

/**
 * NeoBandit: the function buttons (fast-forward, turbo, the menu and the like) aren't game buttons:
 * they sit in a row at the bottom edge of the screen, outside the circles (see BaseLayoutLeft and
 * BaseLayoutRight), fast-forward and turbo in the left corner, the menu in the right one.
 */
@Composable
fun PadKitScope.FunctionButtonMenu() {
    // Systems with a number keypad: the button that shows and hides it, next to the menu.
    if (LocalKeypadButtonEnabled.current) {
        LemuroidFunctionButton(
            id = Id.Key(ComposeTouchLayouts.KEYCODE_KEYPAD),
            icon = R.drawable.button_keypad,
            active = LocalKeypadShown.current,
        )
    }
    LemuroidFunctionButton(id = Id.Key(KeyEvent.KEYCODE_BUTTON_MODE), icon = R.drawable.button_menu)
}

/** Fast-forward then turbo, each when it's turned on. */
@Composable
fun PadKitScope.FunctionButtonsSpeed() {
    if (LocalFastForwardButtonEnabled.current) {
        LemuroidFunctionButton(
            id = Id.Key(ComposeTouchLayouts.KEYCODE_FAST_FORWARD),
            icon = R.drawable.button_fast_forward,
            active = LocalFastForwardActive.current,
        )
    }
    // Hold it and press a button to turn turbo on or off for that button.
    if (LocalTurboButtonEnabled.current) {
        LemuroidFunctionButton(id = Id.Key(ComposeTouchLayouts.KEYCODE_TURBO), icon = R.drawable.button_turbo)
    }
}

@Composable
context(padKit: PadKitScope)
fun LayoutRadialSecondaryDialsScope.SecondaryAnalogLeft() {
    padKit.LemuroidControlAnalog(
        modifier =
            Modifier
                .radialPosition(-80f)
                .radialScale(2.0f),
        id = Id.ContinuousDirection(ComposeTouchLayouts.MOTION_SOURCE_LEFT_STICK),
        analogPressId = Id.Key(KeyEvent.KEYCODE_BUTTON_THUMBL),
    )
}

@Composable
context(padKit: PadKitScope)
fun LayoutRadialSecondaryDialsScope.SecondaryAnalogRight() {
    padKit.LemuroidControlAnalog(
        modifier =
            Modifier
                .radialPosition(+80f - 180f)
                .radialScale(2.0f),
        id = Id.ContinuousDirection(ComposeTouchLayouts.MOTION_SOURCE_RIGHT_STICK),
        analogPressId = Id.Key(KeyEvent.KEYCODE_BUTTON_THUMBR),
    )
}

@Composable
context(padKit: PadKitScope)
fun LayoutRadialSecondaryDialsScope.SecondaryButtonCoin(
    position: Int = 0,
    landscapePosition: Int? = null,
) {
    val position = systemButtonPosition(position, landscapePosition)
    LemuroidControlButton(
        modifier = Modifier.radialPosition(120f - 30f * position).radialScale(SystemButtonScale).systemButtonLift(),
        id = Id.Key(KeyEvent.KEYCODE_BUTTON_SELECT),
        icon = R.drawable.button_coin,
    )
}

object ComposeTouchLayouts {
    const val MOTION_SOURCE_DPAD = 0
    const val MOTION_SOURCE_LEFT_STICK = 1
    const val MOTION_SOURCE_RIGHT_STICK = 2
    const val MOTION_SOURCE_DPAD_AND_LEFT_STICK = 3
    const val MOTION_SOURCE_RIGHT_DPAD = 4

    /** Key sent by the on-screen fast-forward button. It's handled by the app and never sent to the core. */
    const val KEYCODE_FAST_FORWARD = KeyEvent.KEYCODE_MEDIA_FAST_FORWARD

    /** Key sent by the on-screen turbo button. It's handled by the app and never sent to the core. */
    const val KEYCODE_TURBO = KeyEvent.KEYCODE_BUTTON_16

    /** Key sent by the on-screen keypad button. It's handled by the app and never sent to the core. */
    const val KEYCODE_KEYPAD = KeyEvent.KEYCODE_BUTTON_15
}
