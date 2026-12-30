package com.swordfish.lemuroid.lib.storage

import android.content.Context
import android.net.Uri
import android.os.ParcelFileDescriptor
import com.swordfish.lemuroid.lib.library.SystemID
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.nativelib.NativeArcade

/**
 * The files of a game, opened for the emulator. NeoBandit hands every game to LibretroDroid as open
 * files (Storage Access Framework descriptors), zips included; the engine then reads them (unzipping
 * in memory), lets the core open them through the libretro VFS, or gives the core named links to
 * them (see LibretroDroid). Nothing is copied to a cache.
 */
sealed class RomFiles {
    /**
     * [archiveEntry]: when the only file is a zip holding a single ROM, that ROM's name in the zip.
     * [patched]: a copy with a patch, not the file in the library (see GamePatches).
     */
    data class Virtual(
        val files: List<Entry>,
        val archiveEntry: String? = null,
        val patched: Boolean = false,
    ) : RomFiles() {
        data class Entry(
            val filePath: String,
            val fd: ParcelFileDescriptor,
        )
    }

    companion object {
        /** Folder the virtual paths appear in; names inside it are the files' real names. */
        const val VIRTUAL_FILE_PATH = "/virtual/file/path"

        /**
         * Of a MAME 2003-Plus game, those next to it with the rest of its files: its parent's (split sets) and the
         * BIOS's. FBNeo opens them itself, and the other systems have none.
         */
        fun otherArcadeZips(
            context: Context,
            game: Game,
        ): List<Virtual.Entry> {
            if (game.systemId != SystemID.MAME2003PLUS.dbname) return emptyList()
            val romset = NativeArcade.find(game.systemId, game.fileName) ?: return emptyList()
            return romset.zips.drop(1).mapNotNull { zip ->
                SiblingFiles.open(context, Uri.parse(game.fileUri), zip)?.let {
                    Virtual.Entry("$VIRTUAL_FILE_PATH/$zip", it)
                }
            }
        }
    }
}
