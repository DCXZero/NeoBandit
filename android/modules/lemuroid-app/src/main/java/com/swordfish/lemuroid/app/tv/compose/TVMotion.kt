package com.swordfish.lemuroid.app.tv.compose

import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.Easing
import androidx.compose.animation.core.VectorConverter
import androidx.compose.animation.core.tween
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Rect
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.layout.boundsInParent
import androidx.compose.ui.layout.onPlaced
import androidx.compose.ui.platform.LocalLayoutDirection
import androidx.compose.ui.unit.LayoutDirection
import androidx.compose.ui.unit.dp

/** Where a new page comes from: 1 is the end side, or below. */
internal class Way(
    val x: Int = 0,
    val y: Int = 0,
)

private class Entrance(
    val way: Way?,
) {
    /** 1: the page is there. */
    val part = Animatable(if (way == null) 1f else 0f)
}

private class Last<T>(
    var page: T,
)

/**
 * As in the desktop's full screen interface: a new page fades in while it moves to its place. Only the new one is
 * drawn, so it's light for weak TVs. [way] gets the page before and the new one; the first page is just there.
 */
@Composable
internal fun <T> Modifier.entering(
    page: T,
    way: (T, T) -> Way,
): Modifier {
    val last = remember { Last(page) }
    val entrance =
        remember(page) {
            Entrance(if (last.page == page) null else way(last.page, page)).also { last.page = page }
        }
    LaunchedEffect(entrance) { entrance.part.animateTo(1f, ENTERING) }
    val end = if (LocalLayoutDirection.current == LayoutDirection.Rtl) -1 else 1
    return graphicsLayer {
        val from = entrance.way ?: return@graphicsLayer
        val left = 1 - entrance.part.value
        alpha = entrance.part.value
        translationX = from.x * end * left * FAR.toPx()
        translationY = from.y * left * FAR.toPx()
    }
}

/** The open tab's pill, which moves from one tab to another. */
internal class TabMark {
    val places = mutableStateMapOf<TVSection, Rect>()
    val place = Animatable(Rect.Zero, Rect.VectorConverter)
    var tab: TVSection? = null
}

/** For the row of tabs: draws the pill under them. */
@Composable
internal fun Modifier.tabMark(
    mark: TabMark,
    selected: TVSection,
    color: Color,
): Modifier {
    val target = mark.places[selected]
    LaunchedEffect(selected, target) {
        if (target == null) return@LaunchedEffect
        val moves = mark.tab != null && mark.tab != selected
        mark.tab = selected
        if (moves) mark.place.animateTo(target, ENTERING_TAB) else mark.place.snapTo(target)
    }
    val open by rememberUpdatedState(selected)
    return drawBehind {
        // Before the first one is placed by the effect: where its tab is.
        val place = if (mark.tab == null) mark.places[open] ?: return@drawBehind else mark.place.value
        drawRoundRect(color, place.topLeft, place.size, CornerRadius(place.height / 2))
    }
}

/** For each tab. */
internal fun Modifier.tabPlace(
    mark: TabMark,
    tab: TVSection,
): Modifier = onPlaced { mark.places[tab] = it.boundsInParent() }

internal const val ENTERING_MS = 180
private val FAR = 27.dp
private val SLOWING = Easing { 1 - (1 - it) * (1 - it) }
private val ENTERING = tween<Float>(ENTERING_MS, easing = SLOWING)
private val ENTERING_TAB = tween<Rect>(ENTERING_MS, easing = SLOWING)
