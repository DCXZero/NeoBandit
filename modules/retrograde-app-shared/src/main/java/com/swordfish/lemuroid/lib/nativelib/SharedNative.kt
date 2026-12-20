package com.swordfish.lemuroid.lib.nativelib

/**
 * Lemuroid-S: the shared C++ app logic (native/shared in the repository), used on every platform.
 * Kotlin classes that call into it touch [load] first.
 */
object SharedNative {
    init {
        System.loadLibrary("lemuroidshared")
    }

    fun load() = Unit
}
