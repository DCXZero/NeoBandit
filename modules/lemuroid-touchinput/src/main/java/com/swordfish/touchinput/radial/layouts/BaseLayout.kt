package com.swordfish.touchinput.radial.layouts

import android.content.res.Configuration
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.absolutePadding
import androidx.compose.foundation.layout.padding
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.compositionLocalOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.layout.Layout
import androidx.compose.ui.layout.LayoutCoordinates
import androidx.compose.ui.layout.layout
import androidx.compose.ui.layout.onGloballyPositioned
import androidx.compose.ui.layout.onPlaced
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.unit.Constraints
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.coerceAtLeast
import androidx.compose.ui.unit.dp
import androidx.compose.ui.util.lerp
import com.swordfish.touchinput.radial.LocalLemuroidPadTheme
import com.swordfish.touchinput.radial.layouts.shared.FunctionButtonMenu
import com.swordfish.touchinput.radial.layouts.shared.FunctionButtonsSpeed
import com.swordfish.touchinput.radial.settings.TouchControllerSettingsManager
import gg.padkit.PadKitScope
import gg.padkit.layouts.radial.LayoutRadial
import gg.padkit.layouts.radial.secondarydials.LayoutRadialSecondaryDialsScope
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.ceil
import kotlin.math.roundToInt
import kotlin.math.sin

@Composable
fun PadKitScope.BaseLayoutLeft(
    modifier: Modifier = Modifier,
    settings: TouchControllerSettingsManager.Settings,
    primaryDial: @Composable () -> Unit,
    secondaryDials: @Composable LayoutRadialSecondaryDialsScope.() -> Unit,
    functionButtons: @Composable () -> Unit = { FunctionButtonsSpeed() },
    functionRow: FunctionRow = FunctionRow(),
) {
    SharedSizeLayoutRadial(
        side = DialSizeGroup.Side.LEFT,
        outerWidth =
            TouchControllerSettingsManager.MAX_MARGINS.dp * settings.marginX +
                LocalLemuroidPadTheme.current.padding * 2,
        outerHeight =
            TouchControllerSettingsManager.MAX_MARGINS.dp * settings.marginY +
                LocalLemuroidPadTheme.current.padding * 2,
        modifier =
            modifier
                .absolutePadding(
                    left = TouchControllerSettingsManager.MAX_MARGINS.dp * settings.marginX,
                    bottom = TouchControllerSettingsManager.MAX_MARGINS.dp * settings.marginY,
                ).padding(LocalLemuroidPadTheme.current.padding),
        primaryDial = primaryDial,
        secondaryDials = secondaryDials,
        functionButtons = functionButtons,
        functionRow = functionRow,
        primaryDialMaxSize = primaryDialMaxSize(settings),
        functionButtonSize = functionButtonSize(settings),
        secondaryDialsBaseRotationInDegrees = settings.rotation * TouchControllerSettingsManager.MAX_ROTATION,
    )
}

@Composable
fun PadKitScope.BaseLayoutRight(
    modifier: Modifier = Modifier,
    settings: TouchControllerSettingsManager.Settings,
    primaryDial: @Composable () -> Unit,
    secondaryDials: @Composable LayoutRadialSecondaryDialsScope.() -> Unit,
    functionButtons: @Composable () -> Unit = { FunctionButtonMenu() },
    functionRow: FunctionRow = FunctionRow(),
) {
    SharedSizeLayoutRadial(
        side = DialSizeGroup.Side.RIGHT,
        outerWidth =
            TouchControllerSettingsManager.MAX_MARGINS.dp * settings.marginX +
                LocalLemuroidPadTheme.current.padding * 2,
        outerHeight =
            TouchControllerSettingsManager.MAX_MARGINS.dp * settings.marginY +
                LocalLemuroidPadTheme.current.padding * 2,
        modifier =
            modifier
                .absolutePadding(
                    right = TouchControllerSettingsManager.MAX_MARGINS.dp * settings.marginX,
                    bottom = TouchControllerSettingsManager.MAX_MARGINS.dp * settings.marginY,
                ).padding(LocalLemuroidPadTheme.current.padding),
        primaryDial = primaryDial,
        secondaryDials = secondaryDials,
        functionButtons = functionButtons,
        functionRow = functionRow,
        primaryDialMaxSize = primaryDialMaxSize(settings),
        functionButtonSize = functionButtonSize(settings),
        secondaryDialsBaseRotationInDegrees = -settings.rotation * TouchControllerSettingsManager.MAX_ROTATION,
    )
}

/**
 * NeoBandit: the d-pad and the face buttons get the same size. padkit shrinks a side's main dial
 * until its buttons around it fit, so a side with more around it (an analog stick under the d-pad)
 * came out smaller. Each side reports the biggest dial it could fit, and both use the smaller one.
 */
class DialSizeGroup {
    enum class Side { LEFT, RIGHT }

    private val fits = mutableStateMapOf<Side, Int>()

    fun report(
        side: Side,
        fitPx: Int,
    ) {
        // Rounding can make two measures disagree by a pixel: ignoring that keeps it from looping.
        val known = fits[side]
        if (known == null || abs(known - fitPx) > 2) fits[side] = fitPx
    }

    /** The size both sides use, once both have reported. */
    val sharedPx: Int?
        get() = if (fits.size == Side.entries.size) fits.values.min() else null

    private val buttonFits = mutableStateMapOf<Side, Int>()

    /** NeoBandit: the biggest function button [side]'s row fits (see [FunctionRow]). */
    fun reportFunctionButton(
        side: Side,
        px: Int,
    ) {
        val known = buttonFits[side]
        if (known == null || abs(known - px) > 2) buttonFits[side] = px
    }

    /** Both rows use the smaller size, so the buttons match on both sides (DS: three in a row). */
    val sharedFunctionButtonPx: Int?
        get() = if (buttonFits.size == Side.entries.size) buttonFits.values.min() else null

    /** How far below each side's dial center its layout goes, in dial sizes. */
    private val below = mutableStateMapOf<Side, Float>()

    fun reportBelow(
        side: Side,
        ratio: Float,
    ) {
        if (below[side]?.let { abs(it - ratio) < 0.001f } != true) below[side] = ratio
    }

    /**
     * NeoBandit: space to leave under [side] so both dials line up (both sides sit on the bottom of
     * the screen). The side reaching less far below its dial is raised by the difference, so the
     * centers line up exactly. When the difference is big (a stick under one dial and nothing under
     * the other: 3DS, PSP), the emptier side's dial is let down into its free space instead, by at
     * most half a dial, so its top edge is level with the other dial's center. Differences under a
     * quarter of a dial (the buttons around the circles) don't count: those stay exactly aligned.
     */
    fun extraBelowPx(
        side: Side,
        dialPx: Int,
    ): Int {
        if (below.size != Side.entries.size) return 0
        val mine = below[side] ?: return 0
        val difference = (below.values.max() - mine).coerceAtLeast(0f)
        val raise = if (difference < ALIGN_TOLERANCE) difference else difference - minOf(difference, MAX_DIAL_DROP)
        return (raise * dialPx).roundToInt()
    }

    /**
     * NeoBandit: how much lower [side]'s dial sits than the other's (let down into its free space,
     * see [extraBelowPx]), so Start and Select can be lifted back level with the other side's.
     */
    fun dropPx(
        side: Side,
        dialPx: Int,
    ): Int {
        if (below.size != Side.entries.size) return 0
        val mine = below[side] ?: return 0
        val difference = (below.values.max() - mine).coerceAtLeast(0f)
        if (difference < ALIGN_TOLERANCE) return 0
        return (minOf(difference, MAX_DIAL_DROP) * dialPx).roundToInt()
    }

    /**
     * NeoBandit: Start, Select, Coin and the like, in buttons around the circles: they're rarely
     * pressed, so they have the function buttons' size (see [SystemButtonScale]).
     */
    var systemButtonScale by mutableFloatStateOf(DEFAULT_SYSTEM_BUTTON_SCALE)
        private set

    fun reportSystemButtonScale(scale: Float) {
        if (abs(scale - systemButtonScale) > 0.02f) systemButtonScale = scale
    }

    private val floorWidths = mutableStateMapOf<Side, Int>()
    private val floorHeights = mutableStateMapOf<Side, Int>()

    /** NeoBandit: the room [side] needs with every control at its smallest size (see MIN_DIAL_SIZE). */
    fun reportFloor(
        side: Side,
        widthPx: Int,
        heightPx: Int,
    ) {
        if (floorWidths[side]?.let { abs(it - widthPx) <= 2 } != true) floorWidths[side] = widthPx
        if (floorHeights[side]?.let { abs(it - heightPx) <= 2 } != true) floorHeights[side] = heightPx
    }

    /**
     * The narrowest and the shortest the game screen may make a side: below these the controls would
     * go under their smallest sizes, so they cover the game instead.
     */
    val floorWidthPx: Int?
        get() = floorWidths.values.maxOrNull()
    val floorHeightPx: Int?
        get() = floorHeights.values.maxOrNull()
}

/** Provided by the game screen around both sides; without it each side keeps its own size. */
val LocalDialSizeGroup = compositionLocalOf<DialSizeGroup?> { null }

/** NeoBandit: how far this side's dial is let down (see [DialSizeGroup.dropPx]), for its system buttons. */
val LocalDialDropPx = compositionLocalOf { 0 }

@Composable
private fun PadKitScope.SharedSizeLayoutRadial(
    side: DialSizeGroup.Side,
    outerWidth: Dp,
    outerHeight: Dp,
    modifier: Modifier,
    primaryDial: @Composable () -> Unit,
    secondaryDials: @Composable LayoutRadialSecondaryDialsScope.() -> Unit,
    functionButtons: @Composable () -> Unit,
    functionRow: FunctionRow,
    primaryDialMaxSize: Dp,
    functionButtonSize: Dp,
    secondaryDialsBaseRotationInDegrees: Float,
) {
    val group = LocalDialSizeGroup.current
    val density = LocalDensity.current
    val shared = group?.sharedPx?.let { with(density) { it.toDp() } }
    val maxDialPx = with(density) { primaryDialMaxSize.roundToPx() }
    val functionButtonPx = with(density) { functionButtonSize.roundToPx() }
    val minDialPx = with(density) { MIN_DIAL_SIZE.roundToPx() }
    val minFunctionButtonPx = with(density) { MIN_FUNCTION_BUTTON_SIZE.roundToPx() }
    val outerWidthPx = with(density) { outerWidth.roundToPx() }
    val outerHeightPx = with(density) { outerHeight.roundToPx() }
    val maxSize = if (shared != null) minOf(primaryDialMaxSize, shared) else primaryDialMaxSize
    // Size padkit gave the main dial in the last measure.
    val primarySize = remember { intArrayOf(0) }
    // NeoBandit: the circles' height in dial sizes, from the last measure. It follows the layout's
    // shape (rotation), not its size, so it holds while the Size slider moves.
    val heightPerDial = remember { floatArrayOf(0f) }
    val radialCoordinates = remember { arrayOfNulls<LayoutCoordinates>(1) }

    Layout(
        modifier = modifier,
        content = {
            LayoutRadial(
                modifier = Modifier.onPlaced { radialCoordinates[0] = it },
                primaryDial = {
                    Box(
                        modifier =
                            Modifier
                                .layout { measurable, constraints ->
                                    primarySize[0] = constraints.maxWidth
                                    val placeable = measurable.measure(constraints)
                                    layout(placeable.width, placeable.height) { placeable.place(0, 0) }
                                }.onGloballyPositioned { dial ->
                                    val radial = radialCoordinates[0] ?: return@onGloballyPositioned
                                    if (group == null || !radial.isAttached ||
                                        dial.size.height <= 0
                                    ) {
                                        return@onGloballyPositioned
                                    }
                                    val top = radial.localPositionOf(dial, Offset.Zero).y
                                    val belowCenter = radial.size.height - (top + dial.size.height / 2f)
                                    group.reportBelow(side, belowCenter / dial.size.height)
                                },
                    ) { primaryDial() }
                },
                secondaryDials = {
                    val dropPx = group?.sharedPx?.let { group.dropPx(side, minOf(it, maxDialPx)) } ?: 0
                    CompositionLocalProvider(LocalDialDropPx provides dropPx) { secondaryDials() }
                },
                primaryDialMaxSize = maxSize,
                secondaryDialsBaseRotationInDegrees = secondaryDialsBaseRotationInDegrees,
            )
            functionButtons()
        },
    ) { measurables, constraints ->
        // NeoBandit: the room left for the circles is worked out from these constraints alone, in
        // dial sizes, not from the dial of the last measure. The game screen measures the controls
        // twice per frame; when the two measures disagreed (the last dial changed in between while a
        // slider moved), the area above the controls kept the other measure's height.
        // NeoBandit: the function buttons have one size in every system and orientation (see
        // functionButtonSize), smaller only when there's no room for it (small screens, or a row that
        // can't fit the side's width); both sides use the same.
        val count = measurables.size - 1
        val target = minOf(functionButtonPx, referenceFunctionButtonPx(constraints, maxDialPx))
        val fitsWidth =
            if (count > 0 && constraints.hasBoundedWidth) {
                (constraints.maxWidth / (count + FUNCTION_BUTTON_GAP * (count - 1))).toInt()
            } else {
                target
            }
        // Never under the smallest size: a row that doesn't fit then widens the side.
        val ownButton = minOf(target, fitsWidth).coerceAtLeast(minFunctionButtonPx)
        group?.reportFunctionButton(side, ownButton)
        val buttonSize = minOf(ownButton, group?.sharedFunctionButtonPx ?: ownButton)
        val rowHeight = functionRow.heightPx(buttonSize)

        val perDial = heightPerDial[0]
        val radialMaxHeight =
            when {
                !constraints.hasBoundedHeight -> {
                    Constraints.Infinity
                }

                perDial <= 0f -> {
                    constraints.maxHeight
                }

                else -> {
                    val below = (group?.extraBelowPx(side, DIAL_RATIO_UNIT) ?: 0) / DIAL_RATIO_UNIT.toFloat()
                    val dialFit = (constraints.maxHeight - rowHeight).coerceAtLeast(0) / (perDial + below)
                    // A pixel of slack, so rounding doesn't shrink the dial from one measure to the next.
                    ((dialFit * perDial).roundToInt() + 1).coerceAtMost(constraints.maxHeight)
                }
            }
        val placeable =
            measurables.first().measure(
                constraints.copy(minWidth = 0, minHeight = 0, maxHeight = radialMaxHeight.coerceAtLeast(0)),
            )
        // Measuring the circles measured the main dial: its size now is this measure's.
        val dial = primarySize[0]
        if (dial > 0) heightPerDial[0] = placeable.height / dial.toFloat()
        val extra = group?.extraBelowPx(side, dial) ?: 0
        val buttons = measurables.drop(1).map { it.measure(Constraints.fixed(buttonSize, buttonSize)) }
        val gap = (buttonSize * FUNCTION_BUTTON_GAP).roundToInt()
        val rowWidth = buttons.sumOf { it.width } + gap * (buttons.size - 1).coerceAtLeast(0)
        // A row wider than the circles (three buttons) widens the side, instead of reaching out.
        val contentWidth = maxOf(placeable.width, rowWidth)

        if (group != null && dial > 0 && constraints.hasBoundedWidth && constraints.hasBoundedHeight) {
            // The circles are the dial times a fixed ratio (the space under them too), so the biggest
            // dial that fits follows from it. The function row has its own size: it only takes height.
            val fit =
                minOf(
                    constraints.maxWidth * dial / placeable.width.coerceAtLeast(1),
                    (constraints.maxHeight - rowHeight).coerceAtLeast(0) * dial /
                        (placeable.height + extra).coerceAtLeast(1),
                )
            group.report(side, fit)

            // Start, Select and the like get the function buttons' size, never more than the other
            // buttons around the circles.
            val secondaryPx = dial * SECONDARY_BUTTON_SCALE
            group.reportSystemButtonScale((buttonSize / secondaryPx).coerceIn(MIN_SYSTEM_BUTTON_SCALE, 1f))

            // The room this side needs with the dial and the function buttons at their smallest.
            val floorRow = minFunctionButtonPx
            val floorRowWidth =
                buttons.size * floorRow +
                    (floorRow * FUNCTION_BUTTON_GAP).roundToInt() * (buttons.size - 1).coerceAtLeast(0)
            val floorWidth = maxOf(ceil(placeable.width * minDialPx / dial.toFloat()).toInt(), floorRowWidth)
            val floorHeight =
                ceil((placeable.height + extra) * minDialPx / dial.toFloat()).toInt() + functionRow.heightPx(floorRow)
            group.reportFloor(side, floorWidth + outerWidthPx, floorHeight + outerHeightPx)
        }

        // The whole width given (in portrait, half the screen), so the function row reaches its
        // edge; the circles stay in the middle of it.
        val width = maxOf(contentWidth, constraints.minWidth).coerceAtMost(constraints.maxWidth)
        val content = placeable.height + extra + rowHeight
        // Given a taller fixed height than needed, the controls sit at its bottom, like the rest.
        val height = maxOf(content, constraints.minHeight).coerceAtMost(constraints.maxHeight)
        val top = (height - content).coerceAtLeast(0)
        layout(width, height) {
            placeable.place((width - placeable.width) / 2, top)
            // The space that lines the dials up goes between the circles and the function row,
            // which sits at the bottom, in the outer corner.
            var x = if (side == DialSizeGroup.Side.LEFT) 0 else width - rowWidth
            val y = height - buttonSize
            buttons.forEach {
                it.place(x, y)
                x += it.width + gap
            }
        }
    }
}

/**
 * NeoBandit: for layouts with a stick under the circles (N64, 3DS): the row goes up close beside
 * the stick, in the outer corner.
 */
@Composable
internal fun stickFunctionRow(): FunctionRow =
    if (LocalConfiguration.current.orientation == Configuration.ORIENTATION_LANDSCAPE) {
        FunctionRow(spacing = -0.1f)
    } else {
        FunctionRow(spacing = -0.3f)
    }

/** NeoBandit: dial-height differences under this (in dials) still line up exactly. */
private const val ALIGN_TOLERANCE = 0.25f

/** NeoBandit: the most a dial is let down below the other one's center line, in dials (a third: half looked too much). */
private const val MAX_DIAL_DROP = 1f / 3f

/**
 * NeoBandit: the smallest sizes, at any Size setting and on any screen (see
 * modules/lemuroid-touchinput/SIZING.md): a 22 mm d-pad / face-button circle (its buttons 9 mm,
 * shoulders 7 mm, sticks 15 mm follow from it), 6.5 mm function buttons.
 */
private val MIN_DIAL_SIZE = 148.dp
private val MIN_FUNCTION_BUTTON_SIZE = 49.dp

/** Start, Select... before the first measure, and the smallest, in buttons around the circles. */
private const val DEFAULT_SYSTEM_BUTTON_SCALE = 0.9f
private const val MIN_SYSTEM_BUTTON_SCALE = 0.75f

/**
 * NeoBandit: the size of Start, Select, Coin and the like (see [DialSizeGroup.systemButtonScale]),
 * for Modifier.radialScale.
 */
val SystemButtonScale: Float
    @Composable get() = LocalDialSizeGroup.current?.systemButtonScale ?: DEFAULT_SYSTEM_BUTTON_SCALE

/** A dial size for working out sizes per dial ([DialSizeGroup.extraBelowPx]). */
private const val DIAL_RATIO_UNIT = 10_000

/** Size of a button around the circles, in dial sizes. */
private val SECONDARY_BUTTON_SCALE = sin(PI.toFloat() / 12f).let { it / (1f - it) }

/** PlayStation's circles (d-pad with L1, L2 and Select around it), in dial sizes. */
private const val REFERENCE_WIDTH_PER_DIAL = 1.025f
private const val REFERENCE_HEIGHT_PER_DIAL = 1.35f

/**
 * NeoBandit: the most room for a function button: the size PlayStation's L1, L2, R1, R2, Start and
 * Select would have in the same room. Only small screens (or the Size setting at its top) reach it.
 */
private fun referenceFunctionButtonPx(
    constraints: Constraints,
    maxDialPx: Int,
): Int {
    var dial = maxDialPx.toFloat()
    if (constraints.hasBoundedWidth) dial = minOf(dial, constraints.maxWidth / REFERENCE_WIDTH_PER_DIAL)
    if (constraints.hasBoundedHeight) {
        val rowPerDial = SECONDARY_BUTTON_SCALE * (1f + FunctionRow().spacing)
        dial = minOf(dial, constraints.maxHeight / (REFERENCE_HEIGHT_PER_DIAL + rowPerDial))
    }
    return (dial * SECONDARY_BUTTON_SCALE).toInt().coerceAtLeast(0)
}

/** Space between two function buttons, in button sizes. */
private const val FUNCTION_BUTTON_GAP = 0.15f

/**
 * NeoBandit: the function row's look. [spacing]: space between the circles and the row, in button
 * sizes; below 0 the row goes up beside what's lowest under the circles (N64's stick and C-buttons,
 * in the middle).
 */
data class FunctionRow(
    val spacing: Float = 0.1f,
) {
    fun heightPx(buttonPx: Int): Int = (buttonPx * (1f + spacing)).roundToInt().coerceAtLeast(0)
}

/**
 * NeoBandit: the function buttons (fast-forward, turbo, menu, microphone...) have a fixed size,
 * following the Size setting, in every system and orientation (before, they followed each system's
 * dial). It's the size they had on the DS in portrait on a common phone.
 */
private fun functionButtonSize(settings: TouchControllerSettingsManager.Settings): Dp =
    (
        FUNCTION_BUTTON_SIZE *
            lerp(
                TouchControllerSettingsManager.MIN_SCALE,
                TouchControllerSettingsManager.MAX_SCALE,
                settings.scale,
            )
    ).coerceAtLeast(MIN_FUNCTION_BUTTON_SIZE)

private val FUNCTION_BUTTON_SIZE = 53.dp

/**
 * NeoBandit: portrait has room below the game, so the dials may grow until each side fills half
 * the screen's width (padkit shrinks them to fit).
 */
@Composable
private fun primaryDialMaxSize(settings: TouchControllerSettingsManager.Settings): Dp {
    val isPortrait = LocalConfiguration.current.orientation == Configuration.ORIENTATION_PORTRAIT
    val base = if (isPortrait) PORTRAIT_DIAL_SIZE else LANDSCAPE_DIAL_SIZE
    val scaled =
        base *
            lerp(
                TouchControllerSettingsManager.MIN_SCALE,
                TouchControllerSettingsManager.MAX_SCALE,
                settings.scale,
            )
    return scaled.coerceAtLeast(MIN_DIAL_SIZE)
}

private val LANDSCAPE_DIAL_SIZE = 160.dp
private val PORTRAIT_DIAL_SIZE = 200.dp
