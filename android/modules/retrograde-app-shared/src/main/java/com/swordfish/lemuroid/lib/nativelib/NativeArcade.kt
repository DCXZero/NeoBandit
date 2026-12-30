package com.swordfish.lemuroid.lib.nativelib

import com.swordfish.lemuroid.lib.library.db.entity.Game

/** NeoBandit: what the arcade cores' romsets are to each other, in shared C++ (native/shared/src/library/arcade.h). */
object NativeArcade {
    /**
     * [parent]: the set it's a version of. [bios]: the one it needs. [zips]: where the core looks for its files, its
     * own first.
     */
    class Romset(
        val parent: String?,
        val bios: String?,
        val zips: List<String>,
    )

    /** The one in [fileName] ("mslug3.zip"); null if it's all by itself, or [systemDbName] isn't an arcade system. */
    fun find(
        systemDbName: String,
        fileName: String,
    ): Romset? =
        nativeFind(systemDbName, fileName)?.let {
            Romset(it[0].ifEmpty { null }, it[1].ifEmpty { null }, it.drop(2))
        }

    /** The zip open as [fileDescriptor] has the BIOS that [game] needs. */
    fun hasBios(
        game: Game,
        fileDescriptor: Int,
    ): Boolean = nativeHasBios(game.systemId, game.fileName, fileDescriptor)

    /** The BIOS that [game] needs is in the BIOS folder, if its core looks there. */
    fun isBiosInSystemFolder(
        game: Game,
        systemDirectory: String,
    ): Boolean = nativeIsBiosInSystemFolder(game.systemId, game.fileName, systemDirectory)

    init {
        SharedNative.load()
    }

    @JvmStatic private external fun nativeFind(
        system: String,
        fileName: String,
    ): Array<String>?

    @JvmStatic private external fun nativeHasBios(
        system: String,
        fileName: String,
        fileDescriptor: Int,
    ): Boolean

    @JvmStatic private external fun nativeIsBiosInSystemFolder(
        system: String,
        fileName: String,
        systemDirectory: String,
    ): Boolean
}
