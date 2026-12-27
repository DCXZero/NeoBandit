package com.swordfish.lemuroid.lib.nativelib

/** NeoBandit: patches of ROM hacks and translations, in shared C++ (native/shared/src/library/patches.h). */
object NativePatches {
    enum class Result {
        APPLIED,

        /** The game's file is already the patched one. */
        NOT_NEEDED,

        /** Damaged, or for another version of the game. */
        UNUSABLE,
    }

    init {
        SharedNative.load()
    }

    /** False for zips, discs of several files and compressed images. */
    fun canPatch(fileName: String): Boolean = nativeCanPatch(fileName)

    /** The names a patch of [fileName] can have, the best one first. */
    fun patchNames(fileName: String): List<String> = nativePatchNames(fileName)?.toList().orEmpty()

    /** Writes the game open as [gameFile], with the patch open as [patchFile], to the path [target]. */
    fun apply(
        gameFile: Int,
        patchFile: Int,
        target: String,
    ): Result = Result.entries[nativeApply(gameFile, patchFile, target)]

    @JvmStatic private external fun nativeCanPatch(fileName: String): Boolean

    @JvmStatic private external fun nativePatchNames(fileName: String): Array<String>?

    @JvmStatic private external fun nativeApply(
        gameFile: Int,
        patchFile: Int,
        target: String,
    ): Int
}
