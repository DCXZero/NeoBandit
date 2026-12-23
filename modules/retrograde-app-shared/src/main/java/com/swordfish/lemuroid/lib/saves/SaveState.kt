package com.swordfish.lemuroid.lib.saves

import kotlinx.serialization.Serializable

class SaveState(
    val state: ByteArray,
    val metadata: Metadata,
) {
    @Serializable
    data class Metadata(
        val diskIndex: Int = 0,
        val version: Int = 0,
        // NeoBandit: core that made the state (states are kept per system; another core's aren't loaded).
        val coreName: String? = null,
        // NeoBandit: autosaves: which in-game save the game had then (NativeSaves.saveCrc).
        val saveCrc: String? = null,
    )
}
