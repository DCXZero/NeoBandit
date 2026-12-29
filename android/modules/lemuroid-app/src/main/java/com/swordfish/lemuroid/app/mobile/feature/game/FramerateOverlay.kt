package com.swordfish.lemuroid.app.mobile.feature.game

import android.os.SystemClock
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.IntrinsicSize
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.displayCutout
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.AnnotatedString
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.withStyle
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.shared.game.BaseGameScreenViewModel
import com.swordfish.lemuroid.app.shared.game.PerformanceStats
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import kotlin.math.roundToInt

/**
 * NeoBandit: small overlay in a top corner ([right] or left) with the new pictures put on screen per
 * second (lower in 30 fps mode and fast-forward) and the game's speed in percent (frames the core runs
 * per second against its normal framerate). Detailed adds CPU, GPU, RAM, temperatures and thermal
 * throttling from [PerformanceStats], as a table: dim labels, bright values; values the device doesn't
 * let apps read show a greyed NA. Values are coloured: yellow, orange and red when high (or a slow game), green
 * at full speed and when cool. Updated once a second. Settings > Video and Sound > Show FPS.
 */
@Composable
internal fun FramerateCounter(
    viewModel: BaseGameScreenViewModel,
    detailed: Boolean = false,
    right: Boolean = false,
) {
    var fps by remember { mutableStateOf<Pair<Int, Int>?>(null) }
    var stats by remember { mutableStateOf<PerformanceStats.Sample?>(null) }
    val context = LocalContext.current

    LaunchedEffect(detailed) {
        var performanceStats: PerformanceStats? = null
        try {
            if (detailed) performanceStats = withContext(Dispatchers.IO) { PerformanceStats(context) }
            var previous = viewModel.getFrameCounters()
            var previousTime = SystemClock.elapsedRealtime()
            performanceStats?.let { withContext(Dispatchers.IO) { it.sample() } }
            while (true) {
                delay(1000)
                val current = viewModel.getFrameCounters()
                val now = SystemClock.elapsedRealtime()
                val seconds = (now - previousTime).coerceAtLeast(1) / 1000f
                if (current != null && previous != null) {
                    val gameFps = (current[0] - previous[0]) / seconds
                    val normalFps = current.getOrNull(2)?.let { it / 1000f } ?: 0f
                    val speedPercent = if (normalFps > 0f) (gameFps / normalFps * 100).roundToInt() else 0
                    val screenFps = (current[1] - previous[1]) / seconds
                    fps = screenFps.roundToInt() to speedPercent
                }
                stats = performanceStats?.let { withContext(Dispatchers.IO) { it.sample() } }
                previous = current
                previousTime = now
            }
        } finally {
            performanceStats?.close()
        }
    }

    val (screenFps, speedPercent) = fps ?: return
    val textStyle =
        MaterialTheme.typography.labelSmall.copy(
            color = OVERLAY_TEXT,
            // Digits of one width: values don't jitter as they change.
            fontFeatureSettings = "tnum",
        )
    Box(
        modifier = Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.displayCutout).padding(8.dp),
        contentAlignment = if (right) Alignment.TopEnd else Alignment.TopStart,
    ) {
        val panel =
            Modifier
                .overlayPanel()
                .padding(horizontal = 8.dp, vertical = 5.dp)
        val columns = rememberColumns(textStyle)
        Column(modifier = panel.width(IntrinsicSize.Max)) {
            val color = speedColor(speedPercent)
            LastColumnRow("FPS", textStyle, columns.temperature) {
                withStyle(SpanStyle(color = color)) { append("$screenFps") }
            }
            LastColumnRow(stringResource(R.string.performance_speed), textStyle, columns.temperature) {
                withStyle(SpanStyle(color = color)) { append("$speedPercent") }
                withStyle(UNIT) { append("%") }
            }
            if (detailed) DeviceRows(stats, textStyle, columns)
        }
    }
}

/** Widths for the widest values, so that the panel keeps its size as they change. */
private class Columns(
    val usage: Dp,
    val temperature: Dp,
    val throttling: Dp,
)

@Composable
private fun rememberColumns(textStyle: TextStyle): Columns {
    val measurer = rememberTextMeasurer()
    val density = LocalDensity.current
    val na = stringResource(R.string.performance_na)
    val yes = stringResource(R.string.performance_yes)
    val no = stringResource(R.string.performance_no)
    return remember(measurer, density, textStyle, na, yes, no) {
        fun widest(vararg values: AnnotatedString) =
            with(density) { values.maxOf { measurer.measure(it, textStyle, softWrap = false).size.width }.toDp() }

        fun value(
            number: String,
            unit: String,
        ) = buildAnnotatedString {
            append(number)
            withStyle(UNIT) { append(unit) }
        }
        val missing = AnnotatedString(na)
        Columns(
            usage = widest(value("~100", "%"), missing),
            // Also the game's speed: fast-forward goes past 1000%.
            temperature = widest(value("100", "°C"), value("0000", "%"), missing),
            throttling = widest(AnnotatedString(yes), AnnotatedString(no), missing),
        )
    }
}

@Composable
private fun DeviceRows(
    stats: PerformanceStats.Sample?,
    textStyle: TextStyle,
    columns: Columns,
) {
    val na = stringResource(R.string.performance_na)
    val yes = stringResource(R.string.performance_yes)
    val no = stringResource(R.string.performance_no)

    fun AnnotatedString.Builder.number(
        value: Float?,
        unit: String,
        color: Color = OVERLAY_TEXT,
        prefix: String = "",
    ) {
        if (value == null) {
            withStyle(GREYED) { append(na) }
            return
        }
        withStyle(SpanStyle(color = color)) { append(prefix + value.roundToInt()) }
        withStyle(UNIT) { append(unit) }
    }

    Separator()
    TableRow(
        "CPU",
        textStyle,
        columns,
        temperature = { number(stats?.cpuTemp, "°C", temperatureColor(stats?.cpuTemp)) },
    ) {
        number(stats?.appCpu, "%", usageColor(stats?.appCpu))
    }
    TableRow(
        "GPU",
        textStyle,
        columns,
        temperature = { number(stats?.gpuTemp, "°C", temperatureColor(stats?.gpuTemp)) },
    ) {
        // "~": estimated from the GPU's clock speed (the device has no load file apps can read).
        number(
            stats?.gpuUsage,
            "%",
            usageColor(stats?.gpuUsage),
            prefix = if (stats?.gpuUsageEstimated == true) "~" else "",
        )
    }
    TableRow("RAM", textStyle, columns)
    TableRow("  " + stringResource(R.string.performance_app), textStyle, columns) {
        number(stats?.appRam, "%", usageColor(stats?.appRam))
    }
    TableRow("  " + stringResource(R.string.performance_device), textStyle, columns) {
        number(stats?.deviceRam, "%", usageColor(stats?.deviceRam))
    }
    Separator()
    LastColumnRow(stringResource(R.string.performance_throttling), textStyle, columns.throttling) {
        when (stats?.throttling) {
            null -> withStyle(GREYED) { append(na) }
            true -> withStyle(SpanStyle(color = RED)) { append(yes) }
            false -> append(no)
        }
    }
}

/** A table line: the dim label on the left, then usage and temperature, each in its column. */
@Composable
private fun TableRow(
    label: String,
    textStyle: TextStyle,
    columns: Columns,
    temperature: AnnotatedString.Builder.() -> Unit = {},
    usage: AnnotatedString.Builder.() -> Unit = {},
) {
    Row(modifier = Modifier.fillMaxWidth()) {
        Label(label, textStyle)
        Value(textStyle, columns.usage, usage)
        Value(textStyle, columns.temperature, temperature)
    }
}

/** A line with one value, at the end. */
@Composable
private fun LastColumnRow(
    label: String,
    textStyle: TextStyle,
    width: Dp,
    value: AnnotatedString.Builder.() -> Unit,
) {
    Row(modifier = Modifier.fillMaxWidth()) {
        Label(label, textStyle)
        Value(textStyle, width, value)
    }
}

@Composable
private fun RowScope.Label(
    text: String,
    textStyle: TextStyle,
) = Text(text = text, style = textStyle.merge(LABEL.toTextStyle()), softWrap = false, modifier = Modifier.weight(1f))

@Composable
private fun Value(
    textStyle: TextStyle,
    width: Dp,
    text: AnnotatedString.Builder.() -> Unit,
) = Text(
    text = buildAnnotatedString(text),
    style = textStyle,
    textAlign = TextAlign.End,
    softWrap = false,
    modifier = Modifier.padding(start = 8.dp).widthIn(min = width),
)

@Composable
private fun Separator() {
    Box(
        modifier =
            Modifier
                .fillMaxWidth()
                .padding(vertical = 3.dp)
                .height(1.dp)
                .background(Color.White.copy(alpha = 0.18f)),
    )
}

private fun SpanStyle.toTextStyle() = TextStyle(color = color)

/** Green at full speed, yellow a bit slow, red slow. */
private fun speedColor(percent: Int) =
    when {
        percent >= 95 -> GREEN
        percent >= 80 -> YELLOW
        else -> RED
    }

private fun usageColor(percent: Float?) =
    when {
        percent == null || percent < 75f -> OVERLAY_TEXT
        percent < 90f -> YELLOW
        else -> RED
    }

private fun temperatureColor(celsius: Float?) =
    when {
        celsius == null || celsius < 60f -> GREEN
        celsius < 70f -> YELLOW
        celsius < 80f -> ORANGE
        else -> RED
    }

/** Behind what shows over a game: the FPS and the messages. */
internal fun Modifier.overlayPanel() = background(PANEL_COLOR, PANEL_SHAPE).border(1.dp, PANEL_EDGE, PANEL_SHAPE)

// As on desktop (Player::fpsText and overlay.cpp), all Tailwind CSS's: neutral-950 with 10% of the game, an edge
// that keeps it apart from a dark one, neutral-100, green-500, yellow-400, orange-400, red-500, neutral-400 and neutral-500.
private val PANEL_COLOR = Color(0xE60A0A0A)
private val PANEL_EDGE = Color.White.copy(alpha = 0.14f)
private val PANEL_SHAPE = RoundedCornerShape(5.dp)
internal val OVERLAY_TEXT = Color(0xFFF5F5F5)
private val GREEN = Color(0xFF22C55E)
private val YELLOW = Color(0xFFFACC15)
private val ORANGE = Color(0xFFFB923C)
private val RED = Color(0xFFEF4444)
private val LABEL = SpanStyle(color = Color(0xFFA3A3A3))
private val GREYED = SpanStyle(color = Color(0xFF737373))
private val UNIT = LABEL
