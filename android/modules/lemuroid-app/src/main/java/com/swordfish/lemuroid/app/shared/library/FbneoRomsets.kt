package com.swordfish.lemuroid.app.shared.library

import android.content.Context
import timber.log.Timber

/**
 * NeoBandit: what FBNeo's romsets are to each other, from assets/fbneo-romsets.tsv (built from
 * libretro-database's FBNeo DAT by scripts/fbneo-romsets/build.py): a clone's parent. Read once,
 * on first use (about 6,000 lines, a few milliseconds).
 */
object FbneoRomsets {
    @Volatile
    private var parents: Map<String, String>? = null

    /** The set [romset] is a clone of, or null for a parent (or a set FBNeo doesn't know). */
    fun parentOf(
        context: Context,
        romset: String,
    ): String? = load(context)[romset]

    private fun load(context: Context): Map<String, String> =
        parents ?: runCatching {
            context.assets
                .open(ASSET)
                .bufferedReader()
                .useLines { lines ->
                    lines
                        .drop(1)
                        .mapNotNull { line ->
                            val fields = line.split('\t')
                            if (fields.size != 3 || fields[1].isEmpty()) return@mapNotNull null
                            fields[0] to fields[1]
                        }.toMap()
                }
        }.getOrElse {
            Timber.w(it, "Could not read FBNeo romsets")
            emptyMap()
        }.also { parents = it }

    private const val ASSET = "fbneo-romsets.tsv"
}
