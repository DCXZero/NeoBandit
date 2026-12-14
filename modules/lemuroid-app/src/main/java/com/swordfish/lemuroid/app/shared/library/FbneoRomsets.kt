package com.swordfish.lemuroid.app.shared.library

import android.content.Context
import timber.log.Timber

/**
 * Lemuroid-S: what FBNeo's romsets are to each other, from assets/fbneo-romsets.tsv (built from
 * libretro-database's FBNeo DAT by scripts/fbneo-romsets/build.py): a clone's parent, and the BIOS
 * set a game needs (neogeo, pgm...). Read once, on first use (about 6,000 lines, a few milliseconds).
 */
object FbneoRomsets {
    private class Romset(
        val parent: String?,
        val bios: String?,
    )

    @Volatile
    private var romsets: Map<String, Romset>? = null

    /** The set [romset] is a clone of, or null for a parent (or a set FBNeo doesn't know). */
    fun parentOf(
        context: Context,
        romset: String,
    ): String? = load(context)[romset]?.parent

    /** The BIOS set [romset] needs, or null; a BIOS set returns its own name. */
    fun biosOf(
        context: Context,
        romset: String,
    ): String? = load(context)[romset]?.bios

    fun isBios(
        context: Context,
        romset: String,
    ): Boolean = biosOf(context, romset) == romset

    private fun load(context: Context): Map<String, Romset> =
        romsets ?: runCatching {
            context.assets
                .open(ASSET)
                .bufferedReader()
                .useLines { lines ->
                    lines
                        .drop(1)
                        .mapNotNull { line ->
                            val fields = line.split('\t')
                            if (fields.size != 3) return@mapNotNull null
                            fields[0] to Romset(fields[1].ifEmpty { null }, fields[2].ifEmpty { null })
                        }.toMap()
                }
        }.getOrElse {
            Timber.w(it, "Could not read FBNeo romsets")
            emptyMap()
        }.also { romsets = it }

    private const val ASSET = "fbneo-romsets.tsv"
}
