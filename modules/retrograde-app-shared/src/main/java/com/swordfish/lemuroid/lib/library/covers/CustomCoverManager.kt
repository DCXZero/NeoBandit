package com.swordfish.lemuroid.lib.library.covers

import android.content.Context
import android.net.Uri
import android.webkit.MimeTypeMap
import com.swordfish.lemuroid.lib.library.db.entity.Game
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import timber.log.Timber
import java.io.File
import java.io.FileOutputStream
import java.io.IOException

/**
 * Manages custom cover artwork files stored in the app's private external storage.
 *
 * Images are copied into [getCoversDirectory] with a deterministic filename based on the
 * game's database id so that:
 *   - The URI never expires (it's a local file we own).
 *   - Cleanup is trivial: delete the file when the game or the custom artwork is removed.
 */
class CustomCoverManager(
    private val appContext: Context,
) {
    /** Returns (and creates if necessary) the directory for custom covers. */
    fun getCoversDirectory(): File =
        File(
            appContext.getExternalFilesDir(null) ?: throw java.io.IOException("App storage is unavailable"),
            "custom-covers",
        ).apply {
            mkdirs()
        }

    /**
     * Resolves a file extension from the source URI's MIME type.
     * Falls back to "png" if the type can't be determined.
     */
    private fun extensionForUri(sourceUri: Uri): String {
        val mimeType = appContext.contentResolver.getType(sourceUri)
        val ext = MimeTypeMap.getSingleton().getExtensionFromMimeType(mimeType)
        return ext ?: "png"
    }

    /** Build the cover file path for a given game id and extension. */
    private fun coverFileForGame(
        gameId: Int,
        extension: String,
    ): File = File(getCoversDirectory(), "cover_$gameId.$extension")

    /**
     * Copies the image at [sourceUri] into private storage and returns the local
     * file:// URI string that should be persisted in [Game.customCoverUri].
     *
     * Any previously stored cover for this game is deleted so that
     * switching from e.g. a .jpg to a .webp doesn't leave an orphan.
     */
    suspend fun importCover(
        gameId: Int,
        sourceUri: Uri,
    ): String =
        withContext(Dispatchers.IO) {
            // Copied first: the current cover stays when the new one can't be read.
            val newFile = File(getCoversDirectory(), "new_$gameId.tmp")
            try {
                appContext.contentResolver.openInputStream(sourceUri)?.use { input ->
                    FileOutputStream(newFile).use { output -> input.copyTo(output) }
                } ?: throw IOException("Cannot open input stream for $sourceUri")
                deleteCoversForGameId(gameId)
                val destFile = coverFileForGame(gameId, extensionForUri(sourceUri))
                if (!newFile.renameTo(destFile)) throw IOException("Could not save ${destFile.name}")
                Uri.fromFile(destFile).toString()
            } finally {
                newFile.delete()
            }
        }

    /** Deletes the locally-stored cover for [gameId], regardless of extension. */
    fun deleteCover(gameId: Int) {
        deleteCoversForGameId(gameId)
    }

    /**
     * NeoBandit: gives the cover file at [coverUri] (kept from a game that left the library) to
     * [gameId]. Returns its new file:// URI, or null when the file is gone.
     */
    fun moveCover(
        coverUri: String,
        gameId: Int,
    ): String? {
        val source = Uri.parse(coverUri).path?.let { File(it) } ?: return null
        if (!source.isFile || source.parentFile?.canonicalPath != getCoversDirectory().canonicalPath) return null
        val target = coverFileForGame(gameId, source.extension)
        return if (source.renameTo(target)) Uri.fromFile(target).toString() else null
    }

    /** NeoBandit: Factory reset removes every custom cover. */
    fun deleteAllCovers() {
        getCoversDirectory().listFiles()?.forEach { it.delete() }
    }

    /**
     * Deletes any file matching cover_<gameId>.* in the covers directory.
     * This ensures cleanup works regardless of which image format was used.
     */
    private fun deleteCoversForGameId(gameId: Int) {
        val prefix = "cover_$gameId."
        getCoversDirectory()
            .listFiles()
            ?.filter { it.name.startsWith(prefix) }
            ?.forEach { file ->
                val deleted = file.delete()
                Timber.d("Deleted custom cover ${file.name}: $deleted")
            }
    }
}
