package com.swordfish.lemuroid.app.tv.channel

import android.content.ContentProvider
import android.content.ContentValues
import android.content.Context
import android.database.Cursor
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.net.Uri
import android.os.ParcelFileDescriptor
import android.provider.DocumentsContract
import com.swordfish.lemuroid.app.shared.covers.CoverUtils
import com.swordfish.lemuroid.common.bitmap.toBitmap
import com.swordfish.lemuroid.lib.library.db.entity.Game
import java.io.File
import java.io.FileNotFoundException

/**
 * Serves placeholder posters (game initials on a colored square) to the Android TV home screen for
 * recent games without artwork. Lemuroid used an online service (fakeimg.pl) for this; Lemuroid-S
 * draws them on the device. Read-only, and only serves the images it generated.
 */
class PlaceholderPosterProvider : ContentProvider() {
    override fun onCreate() = true

    override fun openFile(
        uri: Uri,
        mode: String,
    ): ParcelFileDescriptor {
        val name = uri.lastPathSegment ?: throw FileNotFoundException()
        if (!FILE_NAME.matches(name) || mode != "r") throw FileNotFoundException()
        val file = File(directory(context!!), name)
        if (!file.exists()) throw FileNotFoundException()
        return ParcelFileDescriptor.open(file, ParcelFileDescriptor.MODE_READ_ONLY)
    }

    override fun getType(uri: Uri) = "image/png"

    override fun query(
        uri: Uri,
        projection: Array<out String>?,
        selection: String?,
        selectionArgs: Array<out String>?,
        sortOrder: String?,
    ): Cursor? = null

    override fun insert(
        uri: Uri,
        values: ContentValues?,
    ): Uri? = null

    override fun delete(
        uri: Uri,
        selection: String?,
        selectionArgs: Array<out String>?,
    ) = 0

    override fun update(
        uri: Uri,
        values: ContentValues?,
        selection: String?,
        selectionArgs: Array<out String>?,
    ) = 0

    companion object {
        private const val SIZE_PX = 512
        private val FILE_NAME = Regex("""\d+(-c?[0-9a-f]+)?\.png""")

        private fun directory(context: Context) = File(context.filesDir, "tv-placeholders").apply { mkdirs() }

        private fun uriOf(
            context: Context,
            file: File,
        ): Uri = Uri.parse("content://${context.packageName}.placeholders/${file.name}")

        /** [game]'s poster file named after [tag], with its older posters (other name, other cover) removed. */
        private fun posterFile(
            context: Context,
            game: Game,
            tag: String,
            prefix: String = "",
        ): File {
            val file = File(directory(context), "${game.id}-$prefix${Integer.toHexString(tag.hashCode())}.png")
            if (!file.exists()) {
                directory(context)
                    .listFiles { f -> f.name == "${game.id}.png" || f.name.startsWith("${game.id}-") }
                    ?.forEach { it.delete() }
            }
            return file
        }

        private fun modifiedStamp(
            context: Context,
            coverUri: String,
        ): Long =
            runCatching {
                val uri = Uri.parse(coverUri)
                if (uri.scheme == "file" || uri.scheme == null) {
                    File(uri.path ?: coverUri).lastModified()
                } else {
                    context.contentResolver
                        .query(uri, arrayOf(DocumentsContract.Document.COLUMN_LAST_MODIFIED), null, null, null)
                        ?.use { if (it.moveToFirst()) it.getLong(0) else 0L } ?: 0L
                }
            }.getOrDefault(0L)

        /** Removes the posters of games no longer in the channel (played less recently, or deleted). */
        fun keepOnly(
            context: Context,
            gameIds: Set<Int>,
        ) {
            directory(context)
                .listFiles()
                ?.filter {
                    it.name
                        .substringBefore('-')
                        .substringBefore('.')
                        .toIntOrNull() !in gameIds
                }?.forEach { it.delete() }
        }

        /**
         * Draws the placeholder poster for [game] (again when its name changes) and returns a uri the
         * TV launcher can read.
         */
        fun posterUri(
            context: Context,
            game: Game,
        ): Uri {
            val file = posterFile(context, game, game.displayName())
            if (!file.exists()) {
                val bitmap = CoverUtils.getFallbackDrawable(game).toBitmap(SIZE_PX, SIZE_PX)
                file.outputStream().use { bitmap.compress(Bitmap.CompressFormat.PNG, 100, it) }
            }
            return uriOf(context, file)
        }

        /**
         * Lemuroid-S: a custom cover (in the app's files, or a picked image only this app may read) as a
         * poster the TV launcher can read. Null if the image can't be read.
         */
        fun customPosterUri(
            context: Context,
            game: Game,
            coverUri: String,
        ): Uri? =
            runCatching {
                // The same cover address can hold a new image (a custom cover picked again): its date
                // is part of the name, so a changed image makes a new poster.
                val file = posterFile(context, game, coverUri + modifiedStamp(context, coverUri), prefix = "c")
                if (!file.exists()) {
                    val source = Uri.parse(coverUri)
                    val bounds = BitmapFactory.Options().apply { inJustDecodeBounds = true }
                    context.contentResolver
                        .openInputStream(
                            source,
                        )?.use { BitmapFactory.decodeStream(it, null, bounds) }
                    var sample = 1
                    while (maxOf(bounds.outWidth, bounds.outHeight) / (sample * 2) >= SIZE_PX) sample *= 2
                    val bitmap =
                        context.contentResolver.openInputStream(source)?.use {
                            BitmapFactory.decodeStream(
                                it,
                                null,
                                BitmapFactory.Options().apply { inSampleSize = sample },
                            )
                        } ?: return@runCatching null
                    file.outputStream().use { bitmap.compress(Bitmap.CompressFormat.PNG, 100, it) }
                }
                uriOf(context, file)
            }.getOrNull()
    }
}
