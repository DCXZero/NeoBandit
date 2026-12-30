package com.swordfish.lemuroid.app.utils.android.settings

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.LocalIndication
import androidx.compose.foundation.ScrollState
import androidx.compose.foundation.background
import androidx.compose.foundation.combinedClickable
import androidx.compose.foundation.gestures.BringIntoViewSpec
import androidx.compose.foundation.gestures.LocalBringIntoViewSpec
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.collectIsFocusedAsState
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.layout.wrapContentHeight
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.ListItem
import androidx.compose.material3.ListItemColors
import androidx.compose.material3.ListItemDefaults
import androidx.compose.material3.LocalContentColor
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedCard
import androidx.compose.material3.ProvideTextStyle
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.material3.SliderState
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.SideEffect
import androidx.compose.runtime.compositionLocalOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.focus.focusProperties
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.input.key.Key
import androidx.compose.ui.input.key.KeyEventType
import androidx.compose.ui.input.key.key
import androidx.compose.ui.input.key.onKeyEvent
import androidx.compose.ui.input.key.onPreviewKeyEvent
import androidx.compose.ui.input.key.type
import androidx.compose.ui.layout.Layout
import androidx.compose.ui.platform.LocalLayoutDirection
import androidx.compose.ui.semantics.clearAndSetSemantics
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.Constraints
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.DpSize
import androidx.compose.ui.unit.LayoutDirection
import androidx.compose.ui.unit.dp
import com.alorma.compose.settings.storage.base.SettingValueState
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.LocalPureBlack
import com.swordfish.lemuroid.app.mobile.shared.compose.ui.panel
import kotlin.math.roundToInt

@OptIn(ExperimentalFoundationApi::class)
@Composable
fun LemuroidSettingsPage(
    modifier: Modifier = Modifier,
    hasHeader: Boolean = false,
    content: @Composable ColumnScope.() -> Unit,
) {
    val scroll = rememberScrollState()
    val usual = LocalBringIntoViewSpec.current
    val backToTop = hasHeader && LocalTVSettingsPage.current
    val spec = if (backToTop) remember(scroll, usual) { BackToTop(scroll, usual) } else usual
    CompositionLocalProvider(LocalBringIntoViewSpec provides spec) {
        Column(
            modifier =
                modifier
                    .fillMaxWidth()
                    .verticalScroll(scroll)
                    .padding(top = 12.dp, bottom = 12.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp),
            content = content,
        )
    }
}

/**
 * NeoBandit: a TV's page only scrolls to what has the focus, and a header can't have it: every row that fits on the
 * screen together with the header shows it.
 */
@OptIn(ExperimentalFoundationApi::class)
private class BackToTop(
    private val scroll: ScrollState,
    private val usual: BringIntoViewSpec,
) : BringIntoViewSpec {
    override fun calculateScrollDistance(
        offset: Float,
        size: Float,
        containerSize: Float,
    ): Float {
        val place = offset + scroll.value
        if (place + size <= containerSize) return (-scroll.value).toFloat()
        return usual.calculateScrollDistance(offset, size, containerSize)
    }
}

/**
 * NeoBandit: true for the pages shown inside the TV interface: they look as its own rows do, with no cards, and
 * the focused row filled with the theme colour.
 */
val LocalTVSettingsPage = staticCompositionLocalOf { false }

/** The focused row of such a page. */
@Composable
internal fun Modifier.tvRowBackground(
    focused: Boolean,
    enabled: Boolean,
): Modifier {
    if (!LocalTVSettingsPage.current) return this
    val colors = MaterialTheme.colorScheme
    val color =
        when {
            !focused -> Color.Transparent
            enabled -> colors.primary
            else -> colors.onSurface.copy(alpha = 0.1f)
        }
    return padding(horizontal = 10.dp).background(color, TV_ROW_SHAPE).padding(horizontal = 6.dp)
}

/** What's in the focused row of such a page: everything takes the colour that reads well on the theme's. */
@Composable
internal fun TVRowColors(
    focused: Boolean,
    content: @Composable () -> Unit,
) {
    if (!LocalTVSettingsPage.current || !focused) return content()
    val colors = MaterialTheme.colorScheme
    MaterialTheme(
        colorScheme =
            colors.copy(
                primary = colors.onPrimary,
                onPrimary = colors.primary,
                onSurface = colors.onPrimary,
                onSurfaceVariant = colors.onPrimary,
                outline = colors.onPrimary,
                error = colors.onPrimary,
                surfaceContainerHighest = Color.Transparent,
                secondaryContainer = colors.onPrimary.copy(alpha = 0.3f),
            ),
    ) {
        CompositionLocalProvider(LocalContentColor provides colors.onPrimary, content = content)
    }
}

private val TV_ROW_SHAPE = RoundedCornerShape(6.dp)

/**
 * NeoBandit: when set (the in-game menu), every settings row has at least this height, whether it
 * shows a subtitle or not, and the slider becomes a single row.
 */
val LocalCompactSettingsRowHeight = compositionLocalOf<Dp?> { null }

@Composable
private fun compactRowModifier(): Modifier =
    LocalCompactSettingsRowHeight.current?.let { Modifier.heightIn(min = it) } ?: Modifier

/**
 * NeoBandit: on a game controller, Start on a focused row does what holding it does (e.g. offer
 * to reset a core setting).
 */
private fun Modifier.startButtonClick(onLongClick: (() -> Unit)?): Modifier {
    if (onLongClick == null) return this
    return onKeyEvent { event ->
        if (event.key != Key.ButtonStart) return@onKeyEvent false
        if (event.type == KeyEventType.KeyUp) onLongClick()
        true
    }
}

@Composable
fun LemuroidSettingsSwitch(
    enabled: Boolean = true,
    state: SettingValueState<Boolean>,
    icon: @Composable (() -> Unit)? = null,
    title: @Composable () -> Unit,
    subtitle: @Composable (() -> Unit)? = null,
    onLongClick: (() -> Unit)? = null,
    onCheckedChange: (Boolean) -> Unit = {},
) {
    val toggle = {
        state.value = !state.value
        onCheckedChange(state.value)
    }
    SettingsRow(
        modifier = compactRowModifier(),
        enabled = enabled,
        icon = icon,
        title = title,
        subtitle = if (LocalCompactSettingsRowHeight.current != null) null else subtitle,
        trailing = { Switch(checked = state.value, onCheckedChange = null, enabled = enabled) },
        onClick = toggle,
        onLongClick = onLongClick,
    )
}

@Composable
fun LemuroidSettingsMenuLink(
    enabled: Boolean = true,
    icon: (@Composable () -> Unit)? = null,
    title: @Composable () -> Unit,
    subtitle: (@Composable () -> Unit)? = null,
    action: (@Composable () -> Unit)? = null,
    onLongClick: (() -> Unit)? = null,
    /** In the in-game menu: what it's set to now, on the right if it fits there next to the whole title. */
    value: String? = null,
    onClick: () -> Unit,
) {
    val compactHeight = LocalCompactSettingsRowHeight.current
    if (compactHeight != null) {
        // One line: the value (subtitle) goes on the right, smaller, instead of under the title.
        val trailing = subtitle ?: action
        ListItem(
            modifier =
                Modifier
                    .heightIn(min = compactHeight)
                    .startButtonClick(onLongClick)
                    .combinedClickable(enabled = enabled, onLongClick = onLongClick, onClick = onClick),
            colors = lemuroidSettingsColor(enabled),
            leadingContent = icon,
            headlineContent = { if (value == null) title() else TitleAndValue(title, value) },
            trailingContent =
                trailing?.let { content ->
                    {
                        Box(modifier = Modifier.widthIn(max = COMPACT_VALUE_MAX_WIDTH)) {
                            ProvideTextStyle(MaterialTheme.typography.bodySmall) { content() }
                        }
                    }
                },
        )
        return
    }
    SettingsRow(
        enabled = enabled,
        icon = icon,
        title = title,
        subtitle = subtitle,
        trailing = action,
        onClick = onClick,
        onLongClick = onLongClick,
    )
}

/**
 * NeoBandit: a settings row: icon, title with an optional description under it, and something on
 * the right. Less padding than Material's list items (at least 72dp for two lines), so more
 * settings fit on screen; it still grows with long descriptions and the font size.
 */
@Composable
private fun SettingsRow(
    modifier: Modifier = Modifier,
    enabled: Boolean,
    icon: (@Composable () -> Unit)?,
    title: @Composable () -> Unit,
    subtitle: (@Composable () -> Unit)?,
    trailing: (@Composable () -> Unit)?,
    onClick: (() -> Unit)?,
    onLongClick: (() -> Unit)? = null,
) {
    val tvPage = LocalTVSettingsPage.current
    val interaction = remember { MutableInteractionSource() }
    val focused by interaction.collectIsFocusedAsState()
    Row(
        modifier =
            modifier
                .fillMaxWidth()
                .heightIn(min = ROW_MIN_HEIGHT)
                .then(
                    if (onClick != null) {
                        Modifier
                            .startButtonClick(onLongClick.takeIf { enabled })
                            .combinedClickable(
                                interactionSource = interaction,
                                indication = if (tvPage) null else LocalIndication.current,
                                // A TV's cursor also goes over the ones that can't be used: it's how pages scroll.
                                enabled = enabled || tvPage,
                                onLongClick = onLongClick.takeIf { enabled },
                                onClick = { if (enabled) onClick() },
                            )
                    } else {
                        Modifier
                    },
                ).tvRowBackground(focused, enabled)
                .padding(horizontal = if (tvPage) 0.dp else 16.dp, vertical = ROW_VERTICAL_PADDING),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(16.dp),
    ) {
        TVRowColors(focused && enabled) { SettingsRowContent(enabled, icon, title, subtitle, trailing) }
    }
}

@Composable
private fun RowScope.SettingsRowContent(
    enabled: Boolean,
    icon: (@Composable () -> Unit)?,
    title: @Composable () -> Unit,
    subtitle: (@Composable () -> Unit)?,
    trailing: (@Composable () -> Unit)?,
) {
    val colors = lemuroidSettingsColor(enabled)
    val tvPage = LocalTVSettingsPage.current
    val type = MaterialTheme.typography
    val titleStyle = if (tvPage) type.titleMedium.copy(fontWeight = FontWeight.SemiBold) else type.bodyLarge
    val subtitleStyle = if (tvPage) type.bodySmall else type.bodyMedium
    if (icon != null) {
        CompositionLocalProvider(LocalContentColor provides colors.leadingIconColor) { icon() }
    }
    Column(modifier = Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(2.dp)) {
        ProvideTextStyle(titleStyle.copy(color = colors.headlineColor)) { title() }
        if (subtitle != null) {
            ProvideTextStyle(subtitleStyle.copy(color = colors.supportingTextColor)) {
                subtitle()
            }
        }
    }
    if (trailing != null) {
        CompositionLocalProvider(LocalContentColor provides colors.trailingIconColor) { trailing() }
    }
}

@Composable
fun LemuroidSettingsGroup(
    modifier: Modifier = Modifier,
    title: @Composable (() -> Unit)? = null,
    content: @Composable ColumnScope.() -> Unit,
) {
    // NeoBandit: transparent, so the page behind (e.g. the see-through in-game menu) shows through.
    Surface(color = Color.Transparent, contentColor = MaterialTheme.colorScheme.onSurface) {
        Column(
            modifier = modifier.fillMaxWidth(),
        ) {
            if (title != null) {
                SettingsGroupTitleSmall(title)
            }
            content()
        }
    }
}

@Composable
fun LemuroidCardSettingsGroup(
    modifier: Modifier = Modifier,
    title: @Composable (() -> Unit)? = null,
    content: @Composable ColumnScope.() -> Unit,
) {
    if (LocalTVSettingsPage.current) return LemuroidSettingsGroup(modifier, title, content)
    Surface(color = Color.Transparent, contentColor = MaterialTheme.colorScheme.onSurface) {
        Column(
            modifier =
                modifier
                    .fillMaxWidth()
                    .padding(start = 16.dp, end = 16.dp),
        ) {
            // NeoBandit: with pure black, the borders take a light tint of the theme color.
            val border =
                if (LocalPureBlack.current) {
                    BorderStroke(1.dp, MaterialTheme.colorScheme.primary.copy(alpha = 0.45f))
                } else {
                    CardDefaults.outlinedCardBorder()
                }
            OutlinedCard(
                colors = CardDefaults.outlinedCardColors(containerColor = MaterialTheme.colorScheme.panel),
                border = border,
            ) {
                // With the rows' own padding, as much room above and below as at the sides.
                val top = if (title == null) CARD_EDGE_PADDING else 0.dp
                Column(modifier = Modifier.padding(top = top, bottom = CARD_EDGE_PADDING)) {
                    if (title != null) {
                        SettingsGroupTitleSmall(title)
                    }
                    content()
                }
            }
        }
    }
}

@Composable
fun LemuroidSettingsSlider(
    modifier: Modifier = Modifier,
    state: SettingValueState<Int>,
    steps: Int,
    enabled: Boolean,
    valueRange: ClosedFloatingPointRange<Float>,
    title: @Composable () -> Unit,
    subtitle: @Composable () -> Unit = { },
    icon: (@Composable () -> Unit)? = null,
    valueLabels: List<String> = emptyList(),
    onValueChange: (Int) -> Unit = {},
) {
    val defaultColors = ListItemDefaults.colors(containerColor = Color.Transparent)
    val disabledColors =
        ListItemDefaults.colors(
            containerColor = Color.Transparent,
            headlineColor = defaultColors.disabledHeadlineColor,
            leadingIconColor = defaultColors.disabledLeadingIconColor,
            trailingIconColor = defaultColors.disabledTrailingIconColor,
            supportingColor = defaultColors.supportingTextColor.copy(alpha = 0.3f),
        )
    val colors = if (enabled) defaultColors else disabledColors

    if (LocalCompactSettingsRowHeight.current != null || LocalTVSettingsPage.current) {
        SliderRow(modifier, state, steps, enabled, valueRange, title, icon, valueLabels, onValueChange)
        return
    }

    // Title with the current value on the right, the slider under them.
    Column(
        modifier =
            modifier
                .fillMaxWidth()
                .padding(start = 16.dp, end = 16.dp, top = ROW_VERTICAL_PADDING, bottom = ROW_VERTICAL_PADDING),
    ) {
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(16.dp)) {
            if (icon != null) {
                CompositionLocalProvider(LocalContentColor provides colors.leadingIconColor) { icon() }
            }
            Box(modifier = Modifier.weight(1f)) {
                ProvideTextStyle(MaterialTheme.typography.bodyLarge.copy(color = colors.headlineColor)) { title() }
            }
            valueLabels.getOrNull(state.value)?.let {
                Text(text = it, style = MaterialTheme.typography.bodyMedium, color = colors.supportingTextColor)
            }
        }
        ProvideTextStyle(MaterialTheme.typography.bodyMedium.copy(color = colors.supportingTextColor)) { subtitle() }
        SlimSlider(
            modifier = Modifier.fillMaxWidth(),
            value = state.value.toFloat(),
            onValueChange = { state.value = it.roundToInt() },
            valueRange = valueRange,
            steps = steps,
            enabled = enabled,
        )
    }
}

/**
 * In the TV interface and the in-game menu: one row, and Left and Right change it while it has the
 * focus (Material's slider would take Up and Down too).
 */
@Composable
private fun SliderRow(
    modifier: Modifier,
    state: SettingValueState<Int>,
    steps: Int,
    enabled: Boolean,
    valueRange: ClosedFloatingPointRange<Float>,
    title: @Composable () -> Unit,
    icon: (@Composable () -> Unit)?,
    valueLabels: List<String>,
    onValueChange: (Int) -> Unit,
) {
    val rightToLeft = LocalLayoutDirection.current == LayoutDirection.Rtl
    val compact = LocalCompactSettingsRowHeight.current != null
    val value = valueLabels.getOrNull(state.value)
    val change = { next: Int ->
        if (next != state.value) {
            state.value = next
            onValueChange(next)
        }
    }
    SettingsRow(
        modifier =
            modifier.then(compactRowModifier()).onPreviewKeyEvent { event ->
                val more = if (rightToLeft) Key.DirectionLeft else Key.DirectionRight
                val less = if (rightToLeft) Key.DirectionRight else Key.DirectionLeft
                if (!enabled || event.type != KeyEventType.KeyDown || (event.key != more && event.key != less)) {
                    return@onPreviewKeyEvent false
                }
                val next = state.value + if (event.key == more) 1 else -1
                // At either end the key moves on.
                (next.toFloat() in valueRange).also { if (it) change(next) }
            },
        enabled = enabled,
        icon = icon,
        title = title,
        subtitle = value?.takeIf { !compact }?.let { { Text(text = it) } },
        trailing = {
            SlimSlider(
                // The row has the focus.
                modifier =
                    Modifier
                        .width(if (compact) COMPACT_SLIDER_WIDTH else TV_SLIDER_WIDTH)
                        .focusProperties { canFocus = false },
                value = state.value.toFloat(),
                onValueChange = { change(it.roundToInt()) },
                valueRange = valueRange,
                steps = steps,
                enabled = enabled,
                // Too close to each other there.
                ticks = !compact,
            )
            if (compact && value != null) SliderValue(value, valueLabels)
        },
        onClick = {},
    )
}

/** As wide as the longest of [all], so the slider stays in place. */
@Composable
private fun SliderValue(
    value: String,
    all: List<String>,
) {
    Box(contentAlignment = Alignment.CenterEnd) {
        val style = MaterialTheme.typography.bodyMedium
        all.forEach { each ->
            val shown = each == value
            Text(
                text = each,
                style = style,
                maxLines = 1,
                modifier = if (shown) Modifier else Modifier.alpha(0f).clearAndSetSemantics { },
            )
        }
    }
}

/** NeoBandit: a slim slider (thin track, round handle) instead of Material's thick one. */
@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun SlimSlider(
    modifier: Modifier,
    value: Float,
    onValueChange: (Float) -> Unit,
    valueRange: ClosedFloatingPointRange<Float>,
    steps: Int,
    enabled: Boolean,
    ticks: Boolean = true,
) {
    val interactionSource = remember { MutableInteractionSource() }
    // Material 3 only takes a custom thumb and track with a SliderState; it follows [value].
    val state = remember(steps, valueRange) { SliderState(value = value, steps = steps, trackRange = valueRange) }
    SideEffect { state.value = value }
    Slider(
        state = state,
        modifier = modifier.height(SLIDER_HEIGHT),
        onValueChange = onValueChange,
        enabled = enabled,
        interactionSource = interactionSource,
        thumb = {
            SliderDefaults.Thumb(
                interactionSource = interactionSource,
                enabled = enabled,
                thumbSize = DpSize(SLIDER_THUMB_SIZE, SLIDER_THUMB_SIZE),
            )
        },
        track = { sliderState: SliderState ->
            SliderDefaults.Track(
                sliderState = sliderState,
                modifier = Modifier.height(SLIDER_TRACK_HEIGHT),
                enabled = enabled,
                thumbTrackGapSize = 0.dp,
                drawStopIndicator = null,
                drawTick = {
                    offset,
                    color,
                    ->
                    if (ticks) drawCircle(color, SliderDefaults.TickSize.toPx() / 2, offset)
                },
            )
        },
    )
}

@Composable
private fun SettingsGroupTitleSmall(title: @Composable () -> Unit) {
    Box(
        modifier =
            Modifier
                .fillMaxWidth()
                .wrapContentHeight()
                .padding(start = 16.dp, end = 16.dp, top = 12.dp, bottom = 4.dp),
        contentAlignment = Alignment.CenterStart,
    ) {
        val primary = MaterialTheme.colorScheme.primary
        val titleStyle = MaterialTheme.typography.labelLarge.copy(color = primary)
        ProvideTextStyle(value = titleStyle) { title() }
    }
}

@Composable
private fun lemuroidSettingsColor(enabled: Boolean): ListItemColors {
    // NeoBandit: rows have no background of their own: the card or the see-through in-game menu
    // behind them shows instead.
    val defaultColors = ListItemDefaults.colors(containerColor = Color.Transparent)

    if (enabled) {
        return defaultColors
    }

    return ListItemDefaults.colors(
        containerColor = Color.Transparent,
        headlineColor = defaultColors.disabledHeadlineColor,
        leadingIconColor = defaultColors.disabledLeadingIconColor,
        trailingIconColor = defaultColors.disabledTrailingIconColor,
        supportingColor = defaultColors.supportingTextColor.copy(alpha = 0.3f),
    )
}

private val COMPACT_SLIDER_WIDTH = 104.dp
private val TV_SLIDER_WIDTH = 200.dp
private val ROW_MIN_HEIGHT = 48.dp
private val SLIDER_HEIGHT = 32.dp
private val SLIDER_THUMB_SIZE = 18.dp
private val SLIDER_TRACK_HEIGHT = 4.dp
private val CARD_EDGE_PADDING = 6.dp
private val ROW_VERTICAL_PADDING = 10.dp

/** [title], and [value] at the end of the line only if both fit in it whole. */
@Composable
private fun TitleAndValue(
    title: @Composable () -> Unit,
    value: String,
) {
    Layout(
        content = {
            Box { title() }
            Text(
                text = value,
                style = MaterialTheme.typography.bodySmall,
                color = MaterialTheme.colorScheme.onSurfaceVariant,
                maxLines = 1,
            )
        },
    ) { (titleRow, valueText), constraints ->
        val gap = TITLE_VALUE_GAP.roundToPx()
        val valueWidth = valueText.maxIntrinsicWidth(constraints.maxHeight)
        val fits = titleRow.maxIntrinsicWidth(constraints.maxHeight) + gap + valueWidth <= constraints.maxWidth
        val placedTitle = titleRow.measure(constraints.copy(minWidth = 0, minHeight = 0))
        val placedValue = if (fits) valueText.measure(Constraints()) else null
        val width = if (constraints.hasBoundedWidth) constraints.maxWidth else placedTitle.width + gap + valueWidth
        val height = maxOf(placedTitle.height, placedValue?.height ?: 0, constraints.minHeight)
        layout(width, height) {
            placedTitle.placeRelative(0, (height - placedTitle.height) / 2)
            placedValue?.placeRelative(width - placedValue.width, (height - placedValue.height) / 2)
        }
    }
}

private val TITLE_VALUE_GAP = 12.dp
private val COMPACT_VALUE_MAX_WIDTH = 160.dp
