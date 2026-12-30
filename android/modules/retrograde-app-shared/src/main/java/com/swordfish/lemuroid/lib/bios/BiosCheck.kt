package com.swordfish.lemuroid.lib.bios

import android.content.Context
import android.net.Uri
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.SystemID
import com.swordfish.lemuroid.lib.library.db.dao.GameDao
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.nativelib.NativeArcade
import com.swordfish.lemuroid.lib.storage.SiblingFiles
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.withContext

/** NeoBandit: a BIOS file that isn't there and that games in the library need. */
data class NeededBios(
    val system: GameSystem,
    val file: String,
    /** Its games don't start without it. */
    val required: Boolean,
    val games: Int,
) {
    /** The core only looks for it next to the games. */
    val besideGames get() = system.id == SystemID.MAME2003PLUS
}

/** NeoBandit: which BIOS files the games in the library need and aren't there. */
class BiosCheck(
    private val context: Context,
    private val biosManager: BiosManager,
    private val gameDao: GameDao,
) {
    /** Looks inside the .zip of arcade games, which may have theirs. */
    suspend fun neededFiles(): List<NeededBios> =
        withContext(Dispatchers.IO) {
            val zips = ArcadeZips()
            val checked =
                gameDao.selectAll().map { game ->
                    ensureActive()
                    val system = GameSystem.findById(game.systemId)
                    BiosManager.CheckedGame(system, game.title, zips.missingBios(game).orEmpty())
                }
            biosManager.neededFiles(checked)
        }

    private inner class ArcadeZips {
        private val inBiosFolder = mutableMapOf<String, Boolean>()

        // The parents' and the BIOS sets' are for many games.
        private val known = mutableMapOf<String, Boolean>()

        /** "neogeo.zip", if [game] needs it and it's in none of the places where its core looks. */
        fun missingBios(game: Game): String? {
            val romset = NativeArcade.find(game.systemId, game.fileName) ?: return null
            val bios = romset.bios ?: return null
            val isThere =
                inBiosFolder.getOrPut("${game.systemId}/$bios") {
                    NativeArcade.isBiosInSystemFolder(game, biosManager.systemDirectory())
                }
            // From the last: most libraries have the BIOS in a .zip of its own, opened once for all of its games.
            if (isThere || romset.zips.asReversed().any { isIn(it, game, bios) }) return null
            return "$bios.zip"
        }

        private fun isIn(
            zip: String,
            game: Game,
            bios: String,
        ): Boolean {
            val folder = game.fileUri.removeSuffix(Uri.encode(game.fileName))
            return known.getOrPut("$folder/$zip/$bios") {
                SiblingFiles.open(context, Uri.parse(game.fileUri), zip)?.use { NativeArcade.hasBios(game, it.fd) }
                    ?: false
            }
        }
    }
}
