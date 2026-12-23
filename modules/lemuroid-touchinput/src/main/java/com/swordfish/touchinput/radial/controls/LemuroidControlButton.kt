package com.swordfish.touchinput.radial.controls

import androidx.compose.foundation.layout.padding
import androidx.compose.runtime.Composable
import androidx.compose.runtime.derivedStateOf
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import com.swordfish.touchinput.radial.LocalLemuroidPadTheme
import com.swordfish.touchinput.radial.ui.LemuroidButtonForeground
import com.swordfish.touchinput.radial.ui.LemuroidControlBackground
import com.swordfish.touchinput.radial.ui.TurboHalo
import gg.padkit.PadKitScope
import gg.padkit.controls.ControlButton
import gg.padkit.ids.Id
import gg.padkit.layouts.radial.secondarydials.LayoutRadialSecondaryDialsScope

@Composable
context(padKit: PadKitScope)
fun LayoutRadialSecondaryDialsScope.LemuroidControlButton(
    modifier: Modifier = Modifier,
    id: Id.Key,
    label: String? = null,
    icon: Int? = null,
    active: Boolean = false,
) {
    padKit.LemuroidFunctionButton(modifier, id, label, icon, active)
}

/** NeoBandit: a round button outside the circles' layout (e.g. in the function buttons' row). */
@Composable
fun PadKitScope.LemuroidFunctionButton(
    modifier: Modifier = Modifier,
    id: Id.Key,
    label: String? = null,
    icon: Int? = null,
    active: Boolean = false,
) {
    val theme = LocalLemuroidPadTheme.current
    ControlButton(
        modifier = modifier.padding(theme.padding),
        id = id,
        foreground = { pressed ->
            // NeoBandit: an active toggle (e.g. fast-forward on) looks held down and lights up with a
            // halo, like a turbo button: easy to see at a glance.
            val shown = remember(pressed, active) { derivedStateOf { pressed.value || active } }
            TurboHalo(id.value, lit = active) { LemuroidButtonForeground(pressed = shown, icon = icon, label = label) }
        },
        background = { LemuroidControlBackground() },
    )
}
