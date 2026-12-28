package com.swordfish.lemuroid.app.shared.input.inputclass

import com.swordfish.lemuroid.app.shared.input.InputKey
import com.swordfish.lemuroid.app.shared.input.lemuroiddevice.LemuroidInputDeviceRemote

/** NeoBandit: a TV remote's keys that go to games (see [LemuroidInputDeviceRemote]). */
object InputClassRemote : InputClass {
    override fun getInputKeys(): Set<InputKey> = LemuroidInputDeviceRemote.INPUT_KEYS

    override fun getAxesMap(): Map<Int, Int> = emptyMap()
}
