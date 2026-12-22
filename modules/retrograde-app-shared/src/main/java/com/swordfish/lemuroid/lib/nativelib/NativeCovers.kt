package com.swordfish.lemuroid.lib.nativelib

/**
 * Lemuroid-S: finds the closest cover libretro has for a game, in shared C++ (native/shared/src/library/covers.h).
 * [list]: the contents of covers.txt. Kept for as long as the app runs.
 */
class NativeCovers(
    list: ByteArray,
) {
    /** [system]: libretro's name of the console. [folder]: "Named_Boxarts", or a screen's when there's no cover. */
    data class Cover(
        val system: String,
        val folder: String,
        val name: String,
    )

    private val pointer = nativeCreate(list)

    /** The cover for a game of [systemDbName], by its [names] in order of preference. */
    fun find(
        systemDbName: String,
        names: List<String>,
    ): Cover? = nativeFind(pointer, systemDbName, names.toTypedArray())?.let { Cover(it[0], it[1], it[2]) }

    companion object {
        init {
            SharedNative.load()
        }

        @JvmStatic private external fun nativeCreate(list: ByteArray): Long

        @JvmStatic private external fun nativeFind(
            pointer: Long,
            systemDbName: String,
            names: Array<String>,
        ): Array<String>?
    }
}
