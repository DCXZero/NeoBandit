package com.swordfish.touchinput.radial

/**
 * Lemuroid-S: the touch controls' button numbers (touch/layout.h): the game's buttons are libretro's
 * (RETRO_DEVICE_ID_JOYPAD_*, 0 to 15), then the app's own, then the number keypad's 12 keys.
 */
object TouchButtons {
    const val L1 = 10
    const val R1 = 11
    const val L2 = 12
    const val R2 = 13

    /** How many are the game's. */
    const val GAME_BUTTONS = 16

    const val FAST_FORWARD = 16
    const val TURBO = 17
    const val KEYPAD = 18
    const val MENU = 19
    const val KEYPAD_FIRST = 20

    fun mask(button: Int) = 1 shl button
}
