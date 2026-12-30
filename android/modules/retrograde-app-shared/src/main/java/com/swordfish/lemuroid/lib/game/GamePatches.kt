package com.swordfish.lemuroid.lib.game

import android.content.Context
import android.net.Uri
import android.os.ParcelFileDescriptor
import android.provider.DocumentsContract
import android.system.Os
import android.system.OsConstants
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.nativelib.NativePatches
import com.swordfish.lemuroid.lib.storage.FileFolders
import com.swordfish.lemuroid.lib.storage.RomFiles
import timber.log.Timber
import java.io.File
import java.io.FileInputStream
import java.util.zip.ZipInputStream

/**
 * NeoBandit: ROM hacks and translations. A BPS, UPS or IPS patch with the game's name, next to the game, is used
 * each time it starts. The game's file never changes: the core gets a patched copy.
 */
class GamePatches(
    private val context: Context,
) {
    /** [files]: what the core opens. [unusable]: the name of a patch that is there but can't be used. */
    class Outcome(
        val files: RomFiles,
        val unusable: String? = null,
    )

    /** Closes the files of [files] that the patched copy takes the place of. */
    fun apply(
        game: Game,
        files: RomFiles,
    ): Outcome {
        val original = (files as? RomFiles.Virtual)?.files?.singleOrNull() ?: return Outcome(files)
        val gameName = files.archiveEntry ?: File(original.filePath).name
        if (!NativePatches.canPatch(gameName)) return Outcome(files)
        val (patchName, patch) = findPatch(game, gameName) ?: return Outcome(files)

        val folder = File(context.cacheDir, "patched")
        return try {
            folder.deleteRecursively()
            folder.mkdirs()
            val target = File(folder, File(gameName).name)
            val result = patch.use { patched(files, original, it, target) }
            Timber.i("Patch $patchName: $result")
            when (result) {
                NativePatches.Result.APPLIED -> {
                    val opened = ParcelFileDescriptor.open(target, ParcelFileDescriptor.MODE_READ_ONLY)
                    runCatching { original.fd.close() }
                    val entry = RomFiles.Virtual.Entry("${RomFiles.VIRTUAL_FILE_PATH}/${target.name}", opened)
                    Outcome(RomFiles.Virtual(listOf(entry), patched = true))
                }

                NativePatches.Result.NOT_NEEDED -> {
                    Outcome(files)
                }

                NativePatches.Result.UNUSABLE -> {
                    Outcome(files, patchName)
                }
            }
        } catch (e: Throwable) {
            // Also out of memory: it needs the game twice.
            Timber.e(e, "The patch $patchName couldn't be used")
            Outcome(files, patchName)
        } finally {
            // An open file stays until it's closed, without taking room afterwards.
            folder.deleteRecursively()
        }
    }

    private fun patched(
        files: RomFiles.Virtual,
        original: RomFiles.Virtual.Entry,
        patch: ParcelFileDescriptor,
        target: File,
    ): NativePatches.Result {
        val entry = files.archiveEntry ?: return NativePatches.apply(original.fd.fd, patch.fd, target.path)
        val unzipped = File(target.parentFile, "unzipped")
        unzip(original.fd, entry, unzipped)
        return ParcelFileDescriptor.open(unzipped, ParcelFileDescriptor.MODE_READ_ONLY).use {
            NativePatches.apply(it.fd, patch.fd, target.path)
        }
    }

    private fun unzip(
        zip: ParcelFileDescriptor,
        entryName: String,
        target: File,
    ) {
        try {
            // Not closed: the game may still be opened from it.
            val stream = ZipInputStream(FileInputStream(zip.fileDescriptor).buffered())
            generateSequence { stream.nextEntry }.first { it.name == entryName }
            target.outputStream().use { stream.copyTo(it) }
        } finally {
            Os.lseek(zip.fileDescriptor, 0, OsConstants.SEEK_SET)
        }
    }

    /** Next to the game: with the name of its file (which can be a zip), or of the game inside. */
    private fun findPatch(
        game: Game,
        gameName: String,
    ): Pair<String, ParcelFileDescriptor>? {
        val uri = Uri.parse(game.fileUri)
        val place = placeOf(uri) ?: return null
        val fileName = place.substringAfterLast('/').substringAfterLast(':')
        val folder = place.removeSuffix(fileName)
        return listOf(fileName, File(gameName).name)
            .distinct()
            .flatMap { NativePatches.patchNames(it) }
            .firstNotNullOfOrNull { name -> open(uri, folder + name)?.let { name to it } }
    }

    /** A path, or a document's ID like "primary:NeoBandit/ROMS/SNES/Game.sfc". Other providers' IDs have no names. */
    private fun placeOf(uri: Uri): String? =
        when {
            uri.scheme == "file" -> uri.path
            uri.authority == EXTERNAL_STORAGE || FileFolders.file(uri) != null -> DocumentsContract.getDocumentId(uri)
            else -> null
        }

    private fun open(
        gameUri: Uri,
        place: String,
    ): ParcelFileDescriptor? =
        runCatching {
            if (gameUri.scheme == "file") {
                ParcelFileDescriptor.open(File(place), ParcelFileDescriptor.MODE_READ_ONLY)
            } else {
                val uri = DocumentsContract.buildDocumentUriUsingTree(gameUri, place)
                context.contentResolver.openFileDescriptor(uri, "r")
            }
        }.getOrNull()

    private companion object {
        const val EXTERNAL_STORAGE = "com.android.externalstorage.documents"
    }
}
