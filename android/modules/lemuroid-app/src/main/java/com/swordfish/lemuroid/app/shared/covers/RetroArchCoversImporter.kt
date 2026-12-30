package com.swordfish.lemuroid.app.shared.covers

import android.content.Context
import android.net.Uri
import android.provider.DocumentsContract
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.library.SystemID
import com.swordfish.lemuroid.lib.storage.DocumentFolder
import com.swordfish.lemuroid.lib.storage.MainFolder
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.withContext
import timber.log.Timber

/**
 * "Import RetroArch Covers": copies artwork from RetroArch's thumbnails folder
 * (thumbnails/<RetroArch console name>/Named_Boxarts|Named_Snaps|Named_Titles) into NeoBandit's
 * covers/<system>/boxarts|screenshots|titles, for the systems NeoBandit runs. Existing files are kept.
 */
class RetroArchCoversImporter(
    private val appContext: Context,
) {
    /** Number of covers copied, or null if the NeoBandit folder or RetroArch's thumbnails aren't available. */
    suspend fun importFrom(
        treeUri: Uri,
        onProgress: (done: Int, all: Int) -> Unit,
    ): Int? =
        withContext(Dispatchers.IO) {
            val mainFolder = MainFolder(appContext)
            if (!mainFolder.isSet()) return@withContext null

            val picked =
                DocumentFolder(
                    appContext.contentResolver,
                    DocumentsContract.buildDocumentUriUsingTree(treeUri, DocumentsContract.getTreeDocumentId(treeUri)),
                )
            val thumbnails =
                if (MainFolder.displayName(appContext, picked.uri) == THUMBNAILS) {
                    picked
                } else {
                    picked.subFolder(THUMBNAILS, create = false)
                } ?: return@withContext null

            // All of them are looked for first: how many there are is known then.
            val missing = mutableListOf<MissingCover>()
            for (console in thumbnails.children().values.filter { it.isDirectory }) {
                val system = mainFolderSystem(console.name) ?: continue
                val consoleFolder = DocumentFolder(appContext.contentResolver, console.uri)
                for (type in consoleFolder.children().values.filter { it.isDirectory && it.name in ARTWORK_FOLDERS }) {
                    val artworkType = ArtworkType.fromLibretroFolder(type.name) ?: continue
                    val target = mainFolder.folder(MainFolder.COVERS, system, artworkType.folderName) ?: continue
                    missing += findMissing(DocumentFolder(appContext.contentResolver, type.uri), target)
                }
            }
            var copied = 0
            missing.forEachIndexed { index, cover ->
                ensureActive()
                onProgress(index, missing.size)
                if (copy(cover)) copied++
            }
            CoverStore.get(appContext).forgetMainFolderListings()
            copied
        }

    private class MissingCover(
        val from: DocumentFolder,
        val file: DocumentFolder.Child,
        val to: DocumentFolder,
    )

    private fun findMissing(
        from: DocumentFolder,
        to: DocumentFolder,
    ): List<MissingCover> {
        val existing = to.children().keys
        return from
            .children()
            .values
            .filter { !it.isDirectory && it.name !in existing && it.name.endsWith(".png", ignoreCase = true) }
            .map { MissingCover(from, it, to) }
    }

    private fun copy(cover: MissingCover): Boolean =
        runCatching { cover.from.read(cover.file)?.let { cover.to.write(cover.file.name, it, null) } }
            .onFailure { Timber.w(it, "Could not copy cover ${cover.file.name}") }
            .getOrNull() != null

    /** RetroArch uses libretro console names ("Nintendo - Game Boy Advance"); NeoBandit uses ES-DE's ("gba"). */
    private fun mainFolderSystem(retroArchName: String): String? {
        if (retroArchName == "MAME") return MainFolder.SYSTEM_FOLDERS[SystemID.MAME2003PLUS]
        val system = GameSystem.all().firstOrNull { it.libretroFullName == retroArchName } ?: return null
        return MainFolder.SYSTEM_FOLDERS[system.id]
    }

    companion object {
        /** RetroArch's own folder name. */
        private const val THUMBNAILS = "thumbnails"
        private val ARTWORK_FOLDERS = ArtworkType.values().map { it.libretroFolder }.toSet()
    }
}
