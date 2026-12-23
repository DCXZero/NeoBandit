package com.swordfish.lemuroid.app.shared.cheats

import android.content.ContentResolver
import android.content.Context
import android.net.Uri
import android.provider.OpenableColumns
import com.swordfish.lemuroid.common.kotlin.calculateCrc32
import com.swordfish.lemuroid.common.kotlin.toStringCRC32
import com.swordfish.lemuroid.lib.library.db.entity.Game
import com.swordfish.lemuroid.lib.storage.local.DocumentFileParser
import timber.log.Timber
import java.io.File
import java.util.zip.CRC32
import java.util.zip.ZipInputStream

/**
 * NeoBandit: the CRC32 of a game's ROM, as GameHacking.org (and No-Intro) identify cartridge games
 * by it. For a zipped game it's the one stored in the zip. Large files (disc images) are skipped: the
 * site doesn't know them by CRC, and reading them would take too long.
 */
object GameCrc {
    private const val MAX_SIZE = 128L * 1024 * 1024
    private val cache = HashMap<Int, String>()

    /** [game]'s CRC32 in lowercase hex, or null when it can't or shouldn't be computed. Blocks. */
    fun of(
        context: Context,
        game: Game,
    ): String? {
        synchronized(cache) { cache[game.id]?.let { return it } }
        val crc =
            runCatching { compute(context.contentResolver, Uri.parse(game.fileUri), game.fileName) }
                .onFailure { Timber.w(it, "Could not compute the CRC32 of ${game.fileName}") }
                .getOrNull()
                ?.lowercase()
        if (crc != null) synchronized(cache) { cache[game.id] = crc }
        return crc
    }

    private fun compute(
        resolver: ContentResolver,
        uri: Uri,
        fileName: String,
    ): String? {
        val size = sizeOf(resolver, uri)
        if (fileName.endsWith(".zip", ignoreCase = true)) {
            return resolver.openInputStream(uri)?.let { stream ->
                ZipInputStream(stream).use { zip ->
                    val entry = DocumentFileParser.findGameEntry(zip, size) ?: return null
                    if (entry.crc != -1L) return entry.crc.toStringCRC32()
                    // Unknown size (-1): could be a whole disc image.
                    if (entry.size < 0 || entry.size > MAX_SIZE) return null
                    // The zip doesn't store it before the data: read the entry.
                    val crc = CRC32()
                    val buffer = ByteArray(64 * 1024)
                    while (true) {
                        val read = zip.read(buffer)
                        if (read < 0) break
                        crc.update(buffer, 0, read)
                    }
                    crc.value.toStringCRC32()
                }
            }
        }
        if (size <= 0 || size > MAX_SIZE) return null
        return resolver.openInputStream(uri)?.calculateCrc32()
    }

    private fun sizeOf(
        resolver: ContentResolver,
        uri: Uri,
    ): Long {
        if (uri.scheme == ContentResolver.SCHEME_FILE) return uri.path?.let { File(it).length() } ?: -1
        return runCatching {
            resolver.query(uri, arrayOf(OpenableColumns.SIZE), null, null, null)?.use { cursor ->
                if (cursor.moveToFirst() && !cursor.isNull(0)) cursor.getLong(0) else -1L
            } ?: -1L
        }.getOrDefault(-1L)
    }
}
