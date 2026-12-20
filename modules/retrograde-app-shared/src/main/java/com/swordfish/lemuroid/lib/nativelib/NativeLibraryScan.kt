package com.swordfish.lemuroid.lib.nativelib

import com.swordfish.lemuroid.lib.library.metadata.GameMetadata

/**
 * Lemuroid-S: game identification and file grouping for the library scan, in shared C++
 * (native/shared/src/library). The game database stays here (Room): callers look up the
 * candidate rows and the C++ side decides.
 */
object NativeLibraryScan {
    init {
        SharedNative.load()
    }

    /** A game database row. */
    class Rom(
        val name: String?,
        val system: String?,
        val romName: String?,
        val developer: String?,
        val title: String?,
        val score: Int?,
    ) {
        internal fun toArray(): Array<String?> = arrayOf(name, system, romName, developer, title, score?.toString())
    }

    /** Arcade systems in order of preference (FBNeo first). */
    val arcadeSystems: List<String> by lazy { nativeArcadeSystems().toList() }

    /** True if the rows named like the file in [arcadeSystems] should be looked up. */
    fun needsArcadeLookup(
        name: String,
        path: String?,
    ): Boolean = nativeNeedsArcadeLookup(name, path)

    /** True if the row with the file's CRC should be looked up. */
    fun needsCrcLookup(crc: String?): Boolean = crc != null && crc != "0"

    /** The game in a file from the database rows found for it, or null. */
    fun identify(
        name: String,
        size: Long,
        crc: String?,
        serial: String?,
        path: String?,
        systemDbName: String?,
        byCrc: Rom?,
        bySerial: Rom?,
        byFileName: Rom?,
        arcade: List<Rom>,
    ): GameMetadata? {
        val result =
            nativeIdentify(
                name,
                size,
                crc,
                serial,
                path,
                systemDbName,
                byCrc?.toArray(),
                bySerial?.toArray(),
                byFileName?.toArray(),
                arcade.map { it.toArray() }.toTypedArray(),
            ) ?: return null
        return GameMetadata(
            name = result[0],
            system = result[1],
            romName = result[2],
            developer = result[3],
            thumbnail = result[4],
            score = result[5]?.toInt(),
        )
    }

    /** True for files whose text [mergeFiles] needs (.cue, .gdi, .m3u). */
    fun isListFile(name: String): Boolean = nativeIsListFile(name)

    /**
     * Groups the files of each game (track lists with their tracks, playlists with their discs).
     * [contents] holds the text of each list file (null when it isn't one or can't be read).
     * Returns, per game, the index of its main file and those of its other files.
     */
    fun mergeFiles(
        names: List<String>,
        contents: List<String?>,
    ): List<Pair<Int, List<Int>>> {
        val encoded = nativeMergeFiles(names.toTypedArray(), contents.toTypedArray())
        val groups = mutableListOf<Pair<Int, List<Int>>>()
        var i = 0
        while (i < encoded.size) {
            val primary = encoded[i]
            val count = encoded[i + 1]
            groups += primary to encoded.slice(i + 2 until i + 2 + count)
            i += 2 + count
        }
        return groups
    }

    @JvmStatic private external fun nativeArcadeSystems(): Array<String>

    @JvmStatic private external fun nativeNeedsArcadeLookup(
        name: String,
        path: String?,
    ): Boolean

    @JvmStatic private external fun nativeIdentify(
        name: String,
        size: Long,
        crc: String?,
        serial: String?,
        path: String?,
        systemDbName: String?,
        byCrc: Array<String?>?,
        bySerial: Array<String?>?,
        byFileName: Array<String?>?,
        arcade: Array<Array<String?>>,
    ): Array<String?>?

    @JvmStatic private external fun nativeIsListFile(name: String): Boolean

    @JvmStatic private external fun nativeMergeFiles(
        names: Array<String>,
        contents: Array<String?>,
    ): IntArray
}
