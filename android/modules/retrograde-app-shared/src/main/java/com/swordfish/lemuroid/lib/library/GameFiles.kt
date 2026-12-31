package com.swordfish.lemuroid.lib.library

import android.content.Context
import android.net.Uri
import android.provider.DocumentsContract
import androidx.documentfile.provider.DocumentFile
import com.swordfish.lemuroid.lib.library.db.RetrogradeDatabase
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.library.db.entity.KeptGameData
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import timber.log.Timber
import java.io.File

/** NeoBandit: the files a game is made of (a disc game has several), to show and delete them. */
class GameFiles(
    private val context: Context,
    private val database: RetrogradeDatabase,
) {
    suspend fun names(game: Game): List<String> =
        withContext(Dispatchers.IO) {
            // Not the game's own: in a zip, that's the file inside it.
            val main = runCatching { nameOf(Uri.parse(game.fileUri)) }.getOrNull() ?: game.fileName
            listOf(main) + dataFiles(game).map { it.fileName }
        }

    /** The game leaves the library with its files. Returns false if some of them are still there. */
    suspend fun delete(game: Game): Boolean =
        withContext(Dispatchers.IO) {
            // The main one last: with one that couldn't be deleted, it may be tried again.
            val others = dataFiles(game).map { delete(Uri.parse(it.fileUri)) }
            val deleted = others.all { it } && delete(Uri.parse(game.fileUri))
            if (deleted) database.removeGames(listOfNotNull(database.gameDao().selectByIdBlocking(game.id)))
            deleted
        }

    /** Those of another game too aren't deleted with this one. */
    private fun dataFiles(game: Game) =
        database.dataFileDao().selectDataFilesForGame(game.id).filter {
            database.dataFileDao().countOfOtherGames(it.fileUri, game.id) == 0
        }

    private fun nameOf(uri: Uri): String? =
        if (uri.scheme == FILE) uri.lastPathSegment else DocumentFile.fromSingleUri(context, uri)?.name

    private fun delete(uri: Uri): Boolean =
        runCatching {
            if (uri.scheme == FILE) {
                val file = File(uri.path!!)
                file.delete() || !file.exists()
            } else {
                DocumentsContract.deleteDocument(context.contentResolver, uri)
            }
        }.onFailure { Timber.w(it, "A game's file couldn't be deleted") }.getOrDefault(false)

    private companion object {
        const val FILE = "file"
    }
}

/**
 * NeoBandit: the user's data (custom cover file included) is kept for when the games are found again, e.g. in a new
 * ROMs folder; only Factory reset clears it.
 */
internal fun RetrogradeDatabase.removeGames(games: List<Game>) =
    runInTransaction {
        keptGameDataDao().insert(games.mapNotNull { KeptGameData.of(it) })
        gameDao().delete(games)
    }
