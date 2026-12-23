package com.swordfish.lemuroid.app.shared.covers

import android.content.Context
import android.graphics.Bitmap
import android.util.LruCache
import coil.imageLoader
import coil.memory.MemoryCache
import coil.request.ImageRequest
import com.swordfish.lemuroid.app.tv.shared.TVHelper
import com.swordfish.lemuroid.lib.library.db.entity.Game
import java.util.Collections

/**
 * NeoBandit: remembers where artwork already loaded sits in the image loader's memory, so a cover
 * scrolled back into view is drawn straight away (the loader itself answers a frame or more later,
 * after looking the artwork up on storage). Also loads the artwork of games about to scroll into view.
 * Artwork is remembered per size, so a big cover never shows a small tile's copy.
 */
object CoverMemory {
    private val keys = LruCache<Pair<Any, Int>, MemoryCache.Key>(KEYS_KEPT)

    // Covers being loaded ahead right now: not queued again while scrolling on.
    private val loading = Collections.synchronizedSet(HashSet<Pair<Any, Int>>())

    fun cached(
        context: Context,
        data: Any?,
        sizePx: Int = 0,
    ): Bitmap? {
        data ?: return null
        val key = keys.get(data to sizePx) ?: return null
        return context.imageLoader.memoryCache
            ?.get(key)
            ?.bitmap
            ?.takeUnless { it.isRecycled }
    }

    fun remember(
        data: Any,
        sizePx: Int,
        key: MemoryCache.Key?,
    ) {
        if (key != null) keys.put(data to sizePx, key)
    }

    /**
     * Loads [games]' artwork into memory in the background (the next ones in a list or grid), at the
     * size of the list's big cover when [big].
     */
    fun prefetch(
        context: Context,
        games: List<Game>,
        big: Boolean = false,
    ) {
        val loader = context.imageLoader
        val sizePx = tvCoverSizePx(context, big)
        games.forEach { game ->
            val data = CoverUtils.coverData(context, game) ?: return@forEach
            if (cached(context, data, sizePx) != null) return@forEach
            val id = data to sizePx
            if (!loading.add(id)) return@forEach
            val request =
                ImageRequest
                    .Builder(context)
                    .data(data)
                    .size(sizePx)
                    .allowRgb565(tvLightCovers(context))
                    .setParameter(CoverFallbackInterceptor.PARAM_FADES_ITSELF, true, memoryCacheKey = null)
                    .listener(
                        onCancel = { loading.remove(id) },
                        onError = { _, _ -> loading.remove(id) },
                        onSuccess = { _, result ->
                            loading.remove(id)
                            remember(data, sizePx, result.memoryCacheKey)
                        },
                    ).build()
            loader.enqueue(request)
        }
    }

    private const val KEYS_KEPT = 1000

    /**
     * The size covers are loaded at on TV (and ahead of time). Low-end TVs load tiles smaller, so more
     * of them stay in memory while scrolling. The list's single big cover is always loaded big.
     */
    fun tvCoverSizePx(
        context: Context,
        big: Boolean = false,
    ): Int =
        when {
            big -> TV_BIG_COVER_SIZE_PX
            TVHelper.isLowEndTV(context) -> LOW_END_TV_COVER_SIZE_PX
            else -> TV_COVER_SIZE_PX
        }

    /** Low-end TVs keep covers in 16-bit colour (half the memory each). */
    fun tvLightCovers(context: Context): Boolean = TVHelper.isLowEndTV(context)

    private const val TV_COVER_SIZE_PX = 384
    private const val LOW_END_TV_COVER_SIZE_PX = 256
    private const val TV_BIG_COVER_SIZE_PX = 512
}
