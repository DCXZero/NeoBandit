package com.swordfish.lemuroid.app.mobile.feature.game

import android.os.SystemClock
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.IntrinsicSize
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.displayCutout
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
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
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.AnnotatedString
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.withStyle
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.em
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.shared.game.BaseGameScreenViewModel
import com.swordfish.lemuroid.app.shared.game.PerformanceStats
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext
import kotlin.math.roundToInt

/**
 * Lemuroid-S: small overlay in a top corner ([right] or left) with the new pictures put on screen per
 * second (lower in 30 fps mode and fast-forward) and the game's speed in percent (frames the core runs
 * per second against its normal framerate). Detailed adds CPU, GPU, RAM, temperatures and thermal
 * throttling from [PerformanceStats], as a table: dim labels, bright values; values the device doesn't
 * let apps read show a greyed NA. Values are coloured: yellow and red when high (or a slow game), green
 * at full speed. Updated once a second. Settings > Video and Sound > Show FPS.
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
            color = Color.White,
            // Digits of one width: values don't jitter as they change.
            fontFeatureSettings = "tnum",
        )
    Box(
        modifier = Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.displayCutout).padding(8.dp),
        contentAlignment = if (right) Alignment.TopEnd else Alignment.TopStart,
    ) {
        val panel =
            Modifier
                .background(PANEL_COLOR, RoundedCornerShape(6.dp))
                .padding(horizontal = 8.dp, vertical = 5.dp)
        if (detailed) {
            DetailedTable(screenFps, speedPercent, stats, textStyle, panel)
        } else {
            Text(text = simpleText(screenFps, speedPercent), style = textStyle, modifier = panel)
        }
    }
}

/** "60 FPS  100%", the numbers coloured by the game's speed. */
private fun simpleText(
    screenFps: Int,
    speedPercent: Int,
): AnnotatedString {
    val color = speedColor(speedPercent)
    return buildAnnotatedString {
        withStyle(SpanStyle(color = color)) { append("$screenFps") }
        withStyle(LABEL) { append(" FPS  ") }
        withStyle(SpanStyle(color = color)) { append("$speedPercent") }
        withStyle(UNIT) { append("%") }
    }
}

@Composable
private fun DetailedTable(
    screenFps: Int,
    speedPercent: Int,
    stats: PerformanceStats.Sample?,
    textStyle: TextStyle,
    modifier: Modifier,
) {
    val na = stringResource(R.string.performance_na)
    val app = stringResource(R.string.performance_app)
    val device = stringResource(R.string.performance_device)
    val yes = stringResource(R.string.performance_yes)
    val no = stringResource(R.string.performance_no)
    val speedColor = speedColor(speedPercent)

    fun AnnotatedString.Builder.number(
        value: Float?,
        unit: String,
        color: Color = Color.White,
        prefix: String = "",
    ) {
        if (value == null) {
            withStyle(GREYED) { append(na) }
            return
        }
        withStyle(SpanStyle(color = color)) { append(prefix + value.roundToInt()) }
        withStyle(UNIT) { append(unit) }
    }

    fun AnnotatedString.Builder.separator() = withStyle(LABEL) { append("  ") }

    Column(modifier = modifier.width(IntrinsicSize.Max)) {
        TableRow("FPS", textStyle) { withStyle(SpanStyle(color = speedColor)) { append("$screenFps") } }
        TableRow(stringResource(R.string.performance_speed), textStyle) {
            withStyle(SpanStyle(color = speedColor)) { append("$speedPercent") }
            withStyle(UNIT) { append("%") }
        }
        Separator()
        TableRow("CPU", textStyle) {
            number(stats?.appCpu, "%", usageColor(stats?.appCpu))
            separator()
            number(stats?.cpuTemp, "°C", temperatureColor(stats?.cpuTemp))
        }
        TableRow("GPU", textStyle) {
            // "~": estimated from the GPU's clock speed (the device has no load file apps can read).
            number(
                stats?.gpuUsage,
                "%",
                usageColor(stats?.gpuUsage),
                prefix = if (stats?.gpuUsageEstimated == true) "~" else "",
            )
            separator()
            number(stats?.gpuTemp, "°C", temperatureColor(stats?.gpuTemp))
        }
        TableRow("RAM", textStyle) {
            withStyle(LABEL) { append("$app ") }
            number(stats?.appRam, "%", usageColor(stats?.appRam))
            separator()
            withStyle(LABEL) { append("$device ") }
            number(stats?.deviceRam, "%", usageColor(stats?.deviceRam))
        }
        Separator()
        TableRow(stringResource(R.string.performance_throttling), textStyle) {
            when (stats?.throttling) {
                null -> withStyle(GREYED) { append(na) }
                true -> withStyle(SpanStyle(color = RED)) { append(yes) }
                false -> append(no)
            }
        }
    }
}

/** A table line: the dim label on the left, the values on the right. */
@Composable
private fun TableRow(
    label: String,
    textStyle: TextStyle,
    values: AnnotatedString.Builder.() -> Unit,
) {
    Row(modifier = Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
        Text(text = label, style = textStyle.merge(LABEL.toTextStyle()))
        Spacer(modifier = Modifier.weight(1f))
        Text(text = buildAnnotatedString(values), style = textStyle, modifier = Modifier.padding(start = 12.dp))
    }
}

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
        percent == null || percent < 75f -> Color.White
        percent < 90f -> YELLOW
        else -> RED
    }

private fun temperatureColor(celsius: Float?) =
    when {
        celsius == null || celsius < 60f -> Color.White
        celsius < 75f -> YELLOW
        else -> RED
    }

private val PANEL_COLOR = Color.Black.copy(alpha = 0.55f)
private val GREEN = Color(0xFF81C784)
private val YELLOW = Color(0xFFFFD54F)
private val RED = Color(0xFFFF7070)
private val LABEL = SpanStyle(color = Color.White.copy(alpha = 0.6f))
private val GREYED = SpanStyle(color = Color.White.copy(alpha = 0.4f))
private val UNIT = SpanStyle(color = Color.White.copy(alpha = 0.6f), fontSize = 0.8.em)
