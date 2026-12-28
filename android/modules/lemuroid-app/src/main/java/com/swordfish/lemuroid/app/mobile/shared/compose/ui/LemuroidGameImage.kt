package com.swordfish.lemuroid.app.mobile.shared.compose.ui

import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.IntSize
import coil.compose.AsyncImagePainter
import coil.compose.rememberAsyncImagePainter
import coil.request.ImageRequest
import com.google.accompanist.drawablepainter.rememberDrawablePainter
import com.swordfish.lemuroid.app.mobile.feature.main.SCREEN_FADE_MS
import com.swordfish.lemuroid.app.shared.covers.CoverFallbackInterceptor
import com.swordfish.lemuroid.app.shared.covers.CoverMemory
import com.swordfish.lemuroid.app.shared.covers.CoverStore
import com.swordfish.lemuroid.app.shared.covers.CoverUtils
import com.swordfish.lemuroid.lib.library.db.entity.Game
import kotlinx.coroutines.delay

@Composable
fun LemuroidGameImage(
    modifier: Modifier = Modifier,
    game: Game,
) {
    LemuroidCoverImage(
        modifier =
            modifier
                .fillMaxWidth()
                .aspectRatio(1.0f),
        game = game,
    )
}

/**
 * NeoBandit: a game's artwork over its generic tile. Artwork already on the phone shows right
 * away; artwork that had to be downloaded fades in over the tile. Artwork shown before (still in
 * memory) is drawn at once, without waiting for the loader; the generic tile only appears when the
 * artwork takes a moment, so stored artwork doesn't flash the tile first.
 */
@Composable
fun LemuroidCoverImage(
    modifier: Modifier = Modifier,
    game: Game,
    tvBig: Boolean = false,
) {
    val context = LocalContext.current
    val fallbackDrawable = remember(game) { CoverUtils.getFallbackDrawable(game) }
    val fallbackPainter = rememberDrawablePainter(drawable = fallbackDrawable)

    val coversVersion by CoverStore.version.collectAsState()
    val coverData = remember(game, coversVersion) { CoverUtils.coverData(context, game) }
    // NeoBandit: on TV every cover is loaded at one size (another for the list's big cover [tvBig]),
    // the one CoverMemory.prefetch loads ahead, so a cover is decoded once and found in memory when it
    // scrolls into view.
    val isTV = rememberIsTV()
    val sizePx = if (isTV) CoverMemory.tvCoverSizePx(context, tvBig) else 0
    val inMemory = remember(coverData, sizePx) { CoverMemory.cached(context, coverData, sizePx)?.asImageBitmap() }
    val painter =
        rememberAsyncImagePainter(
            model =
                ImageRequest
                    .Builder(context)
                    .data(coverData)
                    .setParameter(CoverFallbackInterceptor.PARAM_FADES_ITSELF, true, memoryCacheKey = null)
                    .apply {
                        if (isTV) {
                            size(sizePx)
                            allowRgb565(CoverMemory.tvLightCovers(context))
                        }
                    }.build(),
            contentScale = ContentScale.Crop,
        )

    val state = painter.state
    val loaded = state is AsyncImagePainter.State.Success
    val alpha = remember(coverData) { Animatable(if (loaded) 1f else 0f) }
    var showFallback by remember(coverData) { mutableStateOf(coverData == null) }
    LaunchedEffect(coverData) {
        delay(FALLBACK_DELAY_MS)
        showFallback = true
    }
    LaunchedEffect(state) {
        when {
            state is AsyncImagePainter.State.Error -> {
                showFallback = true
                alpha.snapTo(0f)
            }

            state !is AsyncImagePainter.State.Success -> {
                alpha.snapTo(0f)
            }

            else -> {
                coverData?.let { CoverMemory.remember(it, sizePx, state.result.memoryCacheKey) }
                if (state.result.request.parameters
                        .value<Boolean>(CoverFallbackInterceptor.PARAM_DOWNLOADED) == true
                ) {
                    alpha.animateTo(1f, tween(SCREEN_FADE_MS))
                } else {
                    alpha.snapTo(1f)
                }
            }
        }
    }

    Box(modifier = modifier) {
        // Until the loader answers: the artwork already in memory, or the generic tile. On phones a
        // copy in memory may have been loaded smaller (a list thumbnail); it's only drawn if it's big
        // enough for this spot (checked while drawing, so the first frame still gets it), otherwise
        // the generic tile shows for a moment instead of a blurry cover.
        Box(
            modifier =
                Modifier.fillMaxSize().drawBehind {
                    if (alpha.value >= 1f) return@drawBehind
                    val bitmap = inMemory
                    if (bitmap != null && (isTV || bigEnough(bitmap, size))) {
                        drawCropped(bitmap)
                    } else if (showFallback) {
                        with(fallbackPainter) { draw(size) }
                    }
                },
        )
        Image(
            painter = painter,
            contentDescription = game.displayName(),
            contentScale = ContentScale.Crop,
            modifier = Modifier.fillMaxSize().graphicsLayer { this.alpha = alpha.value },
        )
    }
}

/** At most a slight enlargement: more than that and the copy in memory would look blurry. */
private fun bigEnough(
    bitmap: ImageBitmap,
    size: Size,
): Boolean = size.width <= bitmap.width * MAX_MEMORY_UPSCALE && size.height <= bitmap.height * MAX_MEMORY_UPSCALE

/** Draws [bitmap] filling the area, cropped like ContentScale.Crop. */
private fun DrawScope.drawCropped(bitmap: ImageBitmap) {
    if (size.width <= 0f || size.height <= 0f) return
    val scale = maxOf(size.width / bitmap.width, size.height / bitmap.height)
    val srcWidth = (size.width / scale).toInt().coerceIn(1, bitmap.width)
    val srcHeight = (size.height / scale).toInt().coerceIn(1, bitmap.height)
    drawImage(
        image = bitmap,
        srcOffset = IntOffset((bitmap.width - srcWidth) / 2, (bitmap.height - srcHeight) / 2),
        srcSize = IntSize(srcWidth, srcHeight),
        dstSize = IntSize(size.width.toInt(), size.height.toInt()),
    )
}

private const val MAX_MEMORY_UPSCALE = 1.15f

/** How long stored artwork may take before the generic tile shows instead. */
private const val FALLBACK_DELAY_MS = 150L
