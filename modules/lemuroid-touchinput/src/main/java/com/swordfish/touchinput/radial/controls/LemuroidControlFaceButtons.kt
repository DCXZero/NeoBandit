package com.swordfish.touchinput.radial.controls

import androidx.compose.foundation.layout.padding
import androidx.compose.runtime.Composable
import androidx.compose.runtime.State
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import com.swordfish.touchinput.radial.LocalLemuroidPadTheme
import com.swordfish.touchinput.radial.ui.LemuroidCompositeForeground
import com.swordfish.touchinput.radial.ui.LemuroidControlBackground
import com.swordfish.touchinput.radial.ui.TurboHalo
import gg.padkit.PadKitScope
import gg.padkit.anchors.Anchor
import gg.padkit.controls.ControlFaceButtons
import gg.padkit.ids.Id
import kotlinx.collections.immutable.PersistentList
import kotlinx.collections.immutable.PersistentMap
import kotlinx.collections.immutable.persistentListOf
import kotlinx.collections.immutable.persistentSetOf
import kotlinx.collections.immutable.toPersistentList
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.sin

@Composable
fun PadKitScope.LemuroidControlFaceButtons(
    modifier: Modifier = Modifier,
    rotationInDegrees: Float = 0f,
    ids: PersistentList<Id.Key>,
    includeComposite: Boolean = true,
    applyPadding: Boolean = true,
    trackPointers: Boolean = true,
    background: (@Composable () -> Unit)? = null,
    idsForegrounds: PersistentMap<Id.Key, @Composable (State<Boolean>) -> Unit>,
) {
    val theme = LocalLemuroidPadTheme.current

    // NeoBandit: classic Lemuroid look: the buttons always sit in one round background, with a
    // spot between each pair of neighbours that presses both.
    if (ids.size == 2) {
        // Two buttons fill the circle across, leaving two half-moons: their press-both spots go in
        // the middle of those, not near the rim where padkit puts them.
        val anchors =
            remember(
                ids,
                rotationInDegrees,
                includeComposite,
            ) { twoButtonAnchors(ids, rotationInDegrees, includeComposite) }
        ControlFaceButtons(
            modifier = modifier.run { if (applyPadding) padding(theme.padding) else modifier },
            primaryAnchors = anchors.first,
            compositeAnchors = anchors.second,
            trackPointers = trackPointers,
            foreground = { id, pressed -> TurboHalo(id.value) { (idsForegrounds[id]!!)(pressed) } },
            background = background ?: { LemuroidControlBackground() },
            foregroundComposite = { LemuroidCompositeForeground(it) },
        )
        return
    }

    ControlFaceButtons(
        modifier =
            modifier
                .run { if (applyPadding) padding(theme.padding) else modifier },
        includeComposite = includeComposite,
        ids = ids,
        trackPointers = trackPointers,
        rotationInDegrees = rotationInDegrees,
        foreground = { id, pressed -> TurboHalo(id.value) { (idsForegrounds[id]!!)(pressed) } },
        background = background ?: { LemuroidControlBackground() },
        foregroundComposite = { LemuroidCompositeForeground(it) },
    )
}

@Composable
fun PadKitScope.LemuroidControlFaceButtons(
    modifier: Modifier = Modifier,
    primaryAnchors: PersistentList<Anchor<Id.Key>>,
    background: @Composable () -> Unit = { LemuroidControlBackground() },
    applyPadding: Boolean = true,
    trackPointers: Boolean = true,
    idsForegrounds: PersistentMap<Id.Key, @Composable (State<Boolean>) -> Unit>,
) {
    val theme = LocalLemuroidPadTheme.current
    ControlFaceButtons(
        modifier =
            modifier
                .run { if (applyPadding) padding(theme.padding) else modifier },
        primaryAnchors = primaryAnchors,
        compositeAnchors = persistentListOf(),
        trackPointers = trackPointers,
        foreground = { id, pressed -> TurboHalo(id.value) { (idsForegrounds[id]!!)(pressed) } },
        background = background,
        foregroundComposite = { LemuroidCompositeForeground(it) },
    )
}

/** Size of each of two buttons across a circle, as padkit sizes them, in control sizes. */
private const val TWO_BUTTONS_SIZE = 0.5f

/** Size of a press-both spot, as padkit sizes them. */
private const val COMPOSITE_SIZE = 0.1f

/** How far from the center the press-both spots of two buttons go, in control radiuses. */
private const val TWO_BUTTONS_COMPOSITE_DISTANCE = 0.6f

private fun twoButtonAnchors(
    ids: PersistentList<Id.Key>,
    rotationInDegrees: Float,
    includeComposite: Boolean,
): Pair<PersistentList<Anchor<Id.Key>>, PersistentList<Anchor<Id.Key>>> {
    val rotation = rotationInDegrees * PI.toFloat() / 180f

    fun direction(angle: Float) = Offset(cos(angle), sin(angle))
    val primary =
        ids
            .mapIndexed { index, id ->
                Anchor(direction(rotation + PI.toFloat() * index), persistentSetOf(id), TWO_BUTTONS_SIZE)
            }.toPersistentList()
    if (!includeComposite) return primary to persistentListOf()
    // padkit places an anchor at its offset times the distance it can move, (1 - size) / 2.
    val distance = TWO_BUTTONS_COMPOSITE_DISTANCE / (1f - COMPOSITE_SIZE)
    val composite =
        listOf(PI.toFloat() / 2f, -PI.toFloat() / 2f)
            .map {
                Anchor(direction(rotation + it) * distance, persistentSetOf(ids[0], ids[1]), COMPOSITE_SIZE)
            }.toPersistentList()
    return primary to composite
}
