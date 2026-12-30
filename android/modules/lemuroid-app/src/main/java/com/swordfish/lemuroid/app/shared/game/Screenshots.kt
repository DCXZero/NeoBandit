package com.swordfish.lemuroid.app.shared.game

import android.content.ContentValues
import android.content.Context
import android.graphics.Bitmap
import android.media.MediaScannerConnection
import android.os.Build
import android.os.Environment
import android.provider.MediaStore
import androidx.annotation.RequiresApi
import com.swordfish.lemuroid.common.graphics.takeFullScreenshot
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.libretrodroid.GLRetroView
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.collect
import kotlinx.coroutines.flow.take
import kotlinx.coroutines.withContext
import kotlinx.coroutines.withTimeoutOrNull
import java.io.File
import java.io.IOException
import java.io.OutputStream
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import kotlin.math.roundToInt

/** NeoBandit: pictures of the game, in Pictures/Screenshots/NeoBandit as on Windows and Linux: galleries show them. */
object Screenshots {
    private const val FOLDER = "Screenshots/NeoBandit"
    private const val MIME_TYPE = "image/png"
    private const val TRIES = 3
    private const val FRAMES = 3
    private const val FRAMES_WAIT_MS = 1000L
    private val FORBIDDEN = Regex("[\\\\/:*?\"<>|]")

    /** Saves what [view] shows of [game], without the bars around the picture. Throws if it can't. */
    suspend fun save(
        context: Context,
        view: GLRetroView,
        game: Game,
    ) {
        val time = SimpleDateFormat("yyyy-MM-dd HH-mm-ss-SSS", Locale.US).format(Date())
        store(context, "${game.title.replace(FORBIDDEN, "_")} $time.png", pictureOf(view))
    }

    private suspend fun pictureOf(view: GLRetroView): Bitmap {
        // The menu has just closed: frames drawn since then (the first event is an earlier one, repeated).
        withTimeoutOrNull(FRAMES_WAIT_MS) { view.getGLRetroEvents().take(FRAMES).collect() }
        val screen = view.takeFullScreenshot(TRIES) ?: throw IOException("The screen couldn't be read")
        val bounds = view.pictureBounds()
        val left = (bounds.left * screen.width).roundToInt().coerceIn(0, screen.width - 1)
        val top = (bounds.top * screen.height).roundToInt().coerceIn(0, screen.height - 1)
        val right = (bounds.right * screen.width).roundToInt().coerceIn(left + 1, screen.width)
        val bottom = (bounds.bottom * screen.height).roundToInt().coerceIn(top + 1, screen.height)
        return Bitmap.createBitmap(screen, left, top, right - left, bottom - top)
    }

    private suspend fun store(
        context: Context,
        name: String,
        picture: Bitmap,
    ) = withContext(Dispatchers.IO) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            addToGallery(context, name, picture)
        } else {
            writeFile(context, name, picture)
        }
    }

    private fun write(
        picture: Bitmap,
        output: OutputStream,
    ) {
        // The screen has no transparency, whatever a core leaves in its pixels.
        picture.setHasAlpha(false)
        if (!picture.compress(
                Bitmap.CompressFormat.PNG,
                100,
                output,
            )
        ) {
            throw IOException("The picture couldn't be written")
        }
    }

    @RequiresApi(Build.VERSION_CODES.Q)
    private fun addToGallery(
        context: Context,
        name: String,
        picture: Bitmap,
    ) {
        val resolver = context.contentResolver
        val values =
            ContentValues().apply {
                put(MediaStore.Images.Media.DISPLAY_NAME, name)
                put(MediaStore.Images.Media.MIME_TYPE, MIME_TYPE)
                put(MediaStore.Images.Media.RELATIVE_PATH, "${Environment.DIRECTORY_PICTURES}/$FOLDER")
                put(MediaStore.Images.Media.IS_PENDING, 1)
            }
        val uri =
            resolver.insert(MediaStore.Images.Media.EXTERNAL_CONTENT_URI, values)
                ?: throw IOException("No place for the picture")
        try {
            resolver.openOutputStream(uri)?.use { write(picture, it) } ?: throw IOException("Could not open $name")
            resolver.update(uri, ContentValues().apply { put(MediaStore.Images.Media.IS_PENDING, 0) }, null, null)
        } catch (e: Exception) {
            runCatching { resolver.delete(uri, null, null) }
            throw e
        }
    }

    /** Up to Android 9, with the permission that makes the NeoBandit folder. */
    @Suppress("DEPRECATION")
    private fun writeFile(
        context: Context,
        name: String,
        picture: Bitmap,
    ) {
        val pictures = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_PICTURES)
        val file = File(File(pictures, FOLDER).apply { mkdirs() }, name)
        try {
            file.outputStream().use { write(picture, it) }
        } catch (e: Exception) {
            file.delete()
            throw e
        }
        MediaScannerConnection.scanFile(context, arrayOf(file.path), arrayOf(MIME_TYPE), null)
    }
}
