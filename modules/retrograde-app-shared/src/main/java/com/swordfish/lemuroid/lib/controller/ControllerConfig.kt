package com.swordfish.lemuroid.lib.controller

import com.swordfish.touchinput.radial.sensors.TiltConfiguration
import com.swordfish.touchinput.radial.settings.TouchControllerID
import java.io.Serializable

data class ControllerConfig(
    val name: String,
    val displayName: Int,
    val touchControllerID: TouchControllerID,
    val allowTouchRotation: Boolean = false,
    val allowTouchOverlay: Boolean = true,
    /**
     * NeoBandit: in landscape, the most of the screen's width each side of the controls may take
     * (DS: its side-by-side screens are wide, so smaller controls leave a bigger picture).
     */
    val landscapeSideMaxFraction: Float? = null,
    val mergeDPADAndLeftStickEvents: Boolean = false,
    /**
     * NeoBandit: with [mergeDPADAndLeftStickEvents], a gamepad's d-pad and left stick only move the
     * d-pad, never the core's left stick (Gearcoleco reads that as keypad keys).
     */
    val mergeIntoDPADOnly: Boolean = false,
    val libretroDescriptor: String? = null,
    val libretroId: Int? = null,
    val tiltConfigurations: List<TiltConfiguration> = emptyList(),
) : Serializable {
    fun getTouchControllerConfig(): TouchControllerID.Config = TouchControllerID.getConfig(touchControllerID)
}
