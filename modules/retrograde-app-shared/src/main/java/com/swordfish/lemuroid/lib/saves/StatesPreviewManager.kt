package com.swordfish.lemuroid.lib.saves

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.media.ThumbnailUtils
import com.swordfish.lemuroid.lib.library.CoreID
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.storage.DirectoriesManager
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.io.File
import java.io.FileOutputStream
import kotlin.math.roundToInt

class StatesPreviewManager(
    private val directoriesManager: DirectoriesManager,
) {
    suspend fun getPreviewForSlot(
        game: Game,
        coreID: CoreID,
        index: Int,
        size: Int,
    ): Bitmap? =
        withContext(Dispatchers.IO) {
            val screenshotName = getSlotScreenshotName(game, index)
            val file = getPreviewFile(screenshotName, coreID.coreName)
            val bitmap = BitmapFactory.decodeFile(file.absolutePath)
            ThumbnailUtils.extractThumbnail(bitmap, size, size)
        }

    suspend fun setPreviewForSlot(
        game: Game,
        bitmap: Bitmap,
        coreID: CoreID,
        index: Int,
    ) = withContext(Dispatchers.IO) {
        val screenshotName = getSlotScreenshotName(game, index)
        val file = getPreviewFile(screenshotName, coreID.coreName)
        writePreview(file, bitmap)
    }

    /**
     * Lemuroid-S: previews are shown small (96 dp, cropped), and one is kept per slot of every game played,
     * so they're stored small: long side at most [MAX_STORED_SIZE_PX], JPEG quality [JPEG_QUALITY]
     * (a few KB each instead of 25-40 KB).
     */
    private fun writePreview(
        file: File,
        bitmap: Bitmap,
    ) {
        val scaled = scaledDown(bitmap)
        // Written next to it first, so an interrupted write never leaves a broken preview.
        val temp = File(file.parentFile, file.name + ".tmp")
        FileOutputStream(temp).use { scaled.compress(Bitmap.CompressFormat.JPEG, JPEG_QUALITY, it) }
        if (scaled !== bitmap) scaled.recycle()
        if (!temp.renameTo(file)) {
            file.delete()
            temp.renameTo(file)
        }
    }

    private fun scaledDown(bitmap: Bitmap): Bitmap {
        val longSide = maxOf(bitmap.width, bitmap.height)
        if (longSide <= MAX_STORED_SIZE_PX) return bitmap
        val scale = MAX_STORED_SIZE_PX / longSide.toFloat()
        return Bitmap.createScaledBitmap(
            bitmap,
            (bitmap.width * scale).roundToInt().coerceAtLeast(1),
            (bitmap.height * scale).roundToInt().coerceAtLeast(1),
            true,
        )
    }

    /**
     * Lemuroid-S: shrinks previews saved by earlier versions (bigger, quality 90) the same way. Files
     * already small are skipped by size, so after the first run this only lists the folder.
     */
    fun shrinkOldPreviews() {
        val root = directoriesManager.getStatesPreviewDirectory()
        root
            .walkTopDown()
            .filter {
                it.isFile && it.length() > OLD_PREVIEW_MIN_BYTES && it.extension == "jpg"
            }.forEach {
                runCatching {
                    val bitmap = BitmapFactory.decodeFile(it.absolutePath) ?: return@runCatching
                    writePreview(it, bitmap)
                    bitmap.recycle()
                }
            }
    }

    private fun getPreviewFile(
        fileName: String,
        coreName: String,
    ): File {
        val statesDirectories = File(directoriesManager.getStatesPreviewDirectory(), coreName)
        statesDirectories.mkdirs()
        return File(statesDirectories, fileName)
    }

    private fun getSlotScreenshotName(
        game: Game,
        index: Int,
    ) = "${game.fileName}.slot${index + 1}.jpg"

    /**
     * Lemuroid-S: deletes previews nothing uses any more: of games no longer in the library ([games]), and
     * of states that were deleted. States are only judged deleted when their folder could be read.
     */
    fun removeUnused(
        games: List<Game>,
        statesManager: StatesManager,
    ) {
        val gamesByFile = games.groupBy { it.fileName }
        // One listing per system and core (previews are kept per core, state folders per system).
        val stateNames = mutableMapOf<Pair<String, String>, Set<String>?>()
        val root = directoriesManager.getStatesPreviewDirectory()
        root.listFiles()?.filter { it.isDirectory }?.forEach { coreFolder ->
            val coreName = coreFolder.name
            coreFolder.listFiles()?.forEach { file ->
                val match = PREVIEW_NAME.matchEntire(file.name) ?: return@forEach
                val fileName = match.groupValues[1]
                val slot = match.groupValues[2].toInt()
                val owners = gamesByFile[fileName].orEmpty()
                val unused =
                    owners.isEmpty() ||
                        owners.all { game ->
                            val names =
                                stateNames.getOrPut(game.systemId to coreName) {
                                    statesManager.stateFileNames(game, coreName)
                                } ?: return@all false
                            val stateName = statesManager.stateFileNameForPreviewSlot(game, slot)
                            stateName !in names
                        }
                if (unused) file.delete()
            }
        }
    }

    companion object {
        val PREVIEW_SIZE_DP = 96f

        private const val MAX_STORED_SIZE_PX = 256
        private const val JPEG_QUALITY = 70

        /** Above this, a preview is from an earlier version (new ones are well below). */
        private const val OLD_PREVIEW_MIN_BYTES = 16 * 1024

        /** "<game file name>.slot<N>.jpg" (N = 0 for Autosave). */
        private val PREVIEW_NAME = Regex("""^(.+)\.slot(\d+)\.jpg$""")
    }
}
