package com.swordfish.lemuroid.app.mobile.feature.gamemenu.tilt

import com.swordfish.lemuroid.R
import com.swordfish.touchinput.radial.TouchButtons
import com.swordfish.touchinput.radial.sensors.TiltConfiguration
import com.swordfish.touchinput.radial.sensors.TiltState

enum class TiltConfigurationMenuEntry(
    val configuration: TiltConfiguration,
    val descriptionId: Int,
) {
    TILT_CONFIGURATION_DISABLED(
        TiltConfiguration.Disabled,
        R.string.tilt_configuration_disabled,
    ),
    TILT_CONFIGURATION_CROSS(
        TiltConfiguration.Cross,
        R.string.tilt_configuration_cross,
    ),
    TILT_CONFIGURATION_ANALOG_LEFT(
        TiltConfiguration.Analog(TiltState.STICK_LEFT),
        R.string.tilt_configuration_analog_left,
    ),
    TILT_CONFIGURATION_ANALOG_RIGHT(
        TiltConfiguration.Analog(TiltState.STICK_RIGHT),
        R.string.tilt_configuration_analog_right,
    ),
    TILT_CONFIGURATION_L_R(
        TiltConfiguration.ButtonPair(TouchButtons.L1, TouchButtons.R1),
        R.string.tilt_configuration_buttons_l_r,
    ),
    TILT_CONFIGURATION_L1_R1(
        TiltConfiguration.ButtonPair(TouchButtons.L1, TouchButtons.R1, numbered = true),
        R.string.tilt_configuration_buttons_l1_r1,
    ),
    TILT_CONFIGURATION_L2_R2(
        TiltConfiguration.ButtonPair(TouchButtons.L2, TouchButtons.R2),
        R.string.tilt_configuration_buttons_l2_r2,
    ),
    ;

    companion object {
        fun fromTiltConfiguration(tiltConfiguration: TiltConfiguration): TiltConfigurationMenuEntry =
            TiltConfigurationMenuEntry.entries
                .firstOrNull { it.configuration == tiltConfiguration }
                ?: TILT_CONFIGURATION_DISABLED
    }
}
