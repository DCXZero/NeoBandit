package com.swordfish.lemuroid.lib.saves

import com.swordfish.lemuroid.lib.nativelib.NativeSaves

/**
 * Reads save states written by RetroArch (or Lemuroid) and returns the core's raw state data:
 * RetroArch's compressed "rzip" files and its "RASTATE" container, and Lemuroid's gzip.
 * Lemuroid-S: the formats are handled in shared C++ (native/shared/src/saves/statefiles.cpp).
 */
object RetroArchStates {
    /** Compresses [state] in RetroArch's rzip format, so the file stays small and RetroArch can load it. */
    fun encodeRzip(state: ByteArray): ByteArray = NativeSaves.encodeRzip(state)

    /** The core's state data in [bytes], or null if the file is damaged. */
    fun decode(bytes: ByteArray): ByteArray? = NativeSaves.decodeState(bytes)
}
