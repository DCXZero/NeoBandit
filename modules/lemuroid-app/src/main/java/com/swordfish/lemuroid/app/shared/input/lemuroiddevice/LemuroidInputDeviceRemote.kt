package com.swordfish.lemuroid.app.shared.input.lemuroiddevice

import android.content.Context
import android.view.InputDevice
import android.view.KeyEvent
import com.swordfish.lemuroid.app.shared.input.InputDeviceManager
import com.swordfish.lemuroid.app.shared.input.RetroKey
import com.swordfish.lemuroid.app.shared.input.bindingsOf
import com.swordfish.lemuroid.app.shared.input.inputKeysOf
import com.swordfish.lemuroid.app.shared.input.supportsAllKeys
import com.swordfish.lemuroid.app.shared.settings.GameShortcutType
import com.swordfish.lemuroid.app.tv.shared.TVHelper

/**
 * NeoBandit: a TV remote (a D-pad and OK, no letters) plays too, on TVs, for fun: the D-pad, OK as A,
 * and the number, colour, channel and play keys as the other buttons. Back and Menu stay free for the
 * in-game menu. It always plays as player 1, next to a controller.
 */
class LemuroidInputDeviceRemote(
    private val device: InputDevice,
) : LemuroidInputDevice {
    override fun getCustomizableKeys(): List<RetroKey> = InputDeviceManager.OUTPUT_KEYS

    override fun getDefaultBindings() = DEFAULT_BINDINGS

    override fun isEnabledByDefault(appContext: Context): Boolean = TVHelper.isTV(appContext)

    override fun getSupportedShortcuts(): List<GameShortcutType> = emptyList()

    override fun isSupported(): Boolean = !device.isVirtual && device.supportsAllKeys(REMOTE_KEYS)

    companion object {
        private val REMOTE_KEYS =
            inputKeysOf(
                KeyEvent.KEYCODE_DPAD_UP,
                KeyEvent.KEYCODE_DPAD_DOWN,
                KeyEvent.KEYCODE_DPAD_LEFT,
                KeyEvent.KEYCODE_DPAD_RIGHT,
                KeyEvent.KEYCODE_DPAD_CENTER,
            )

        /** A D-pad and OK on a device without letters: a remote, not a keyboard or a controller. */
        fun isRemote(device: InputDevice): Boolean =
            device.keyboardType != InputDevice.KEYBOARD_TYPE_ALPHABETIC &&
                (device.sources and InputDevice.SOURCE_DPAD) == InputDevice.SOURCE_DPAD &&
                device.supportsAllKeys(REMOTE_KEYS)

        /** The keys games get from a remote (all the others, Back and Menu, stay with the app). */
        val INPUT_KEYS get() = DEFAULT_BINDINGS.keys

        private val DEFAULT_BINDINGS =
            bindingsOf(
                KeyEvent.KEYCODE_DPAD_UP to KeyEvent.KEYCODE_DPAD_UP,
                KeyEvent.KEYCODE_DPAD_DOWN to KeyEvent.KEYCODE_DPAD_DOWN,
                KeyEvent.KEYCODE_DPAD_LEFT to KeyEvent.KEYCODE_DPAD_LEFT,
                KeyEvent.KEYCODE_DPAD_RIGHT to KeyEvent.KEYCODE_DPAD_RIGHT,
                KeyEvent.KEYCODE_DPAD_CENTER to KeyEvent.KEYCODE_BUTTON_A,
                KeyEvent.KEYCODE_ENTER to KeyEvent.KEYCODE_BUTTON_A,
                // Colour keys, in the usual order of the face buttons.
                KeyEvent.KEYCODE_PROG_RED to KeyEvent.KEYCODE_BUTTON_B,
                KeyEvent.KEYCODE_PROG_GREEN to KeyEvent.KEYCODE_BUTTON_Y,
                KeyEvent.KEYCODE_PROG_YELLOW to KeyEvent.KEYCODE_BUTTON_X,
                KeyEvent.KEYCODE_PROG_BLUE to KeyEvent.KEYCODE_BUTTON_START,
                // Number keys: shoulders in the corners, face buttons in the middle.
                KeyEvent.KEYCODE_1 to KeyEvent.KEYCODE_BUTTON_L1,
                KeyEvent.KEYCODE_2 to KeyEvent.KEYCODE_BUTTON_X,
                KeyEvent.KEYCODE_3 to KeyEvent.KEYCODE_BUTTON_R1,
                KeyEvent.KEYCODE_4 to KeyEvent.KEYCODE_BUTTON_Y,
                KeyEvent.KEYCODE_5 to KeyEvent.KEYCODE_BUTTON_B,
                KeyEvent.KEYCODE_6 to KeyEvent.KEYCODE_BUTTON_A,
                KeyEvent.KEYCODE_7 to KeyEvent.KEYCODE_BUTTON_L2,
                KeyEvent.KEYCODE_8 to KeyEvent.KEYCODE_BUTTON_SELECT,
                KeyEvent.KEYCODE_9 to KeyEvent.KEYCODE_BUTTON_R2,
                KeyEvent.KEYCODE_0 to KeyEvent.KEYCODE_BUTTON_START,
                // Channel and play keys.
                KeyEvent.KEYCODE_CHANNEL_UP to KeyEvent.KEYCODE_BUTTON_START,
                KeyEvent.KEYCODE_CHANNEL_DOWN to KeyEvent.KEYCODE_BUTTON_SELECT,
                KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE to KeyEvent.KEYCODE_BUTTON_START,
                KeyEvent.KEYCODE_MEDIA_PLAY to KeyEvent.KEYCODE_BUTTON_START,
                KeyEvent.KEYCODE_PAGE_UP to KeyEvent.KEYCODE_BUTTON_L1,
                KeyEvent.KEYCODE_PAGE_DOWN to KeyEvent.KEYCODE_BUTTON_R1,
            )
    }
}
