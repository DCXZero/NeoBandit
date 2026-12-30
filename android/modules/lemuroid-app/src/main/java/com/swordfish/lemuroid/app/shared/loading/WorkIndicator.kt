package com.swordfish.lemuroid.app.shared.loading

import androidx.compose.animation.AnimatedVisibility
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.widthIn
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import com.swordfish.lemuroid.app.shared.library.PendingOperationsMonitor
import com.swordfish.lemuroid.app.shared.library.WorkProgress

/** NeoBandit: along the bottom edge of the phone's title bar, while something runs. It takes no room. */
@Composable
fun WorkEdgeLine(
    running: PendingOperationsMonitor.Running?,
    modifier: Modifier = Modifier,
) {
    // Still there while it goes away.
    var last by remember { mutableStateOf(running) }
    if (running != null) last = running
    WorkBar(last?.let { progressOf(it) }?.part, modifier.fillMaxWidth().height(EDGE_HIGH))
}

/** What runs, below the line: only this moves the page. */
@Composable
fun WorkEdgeText(running: PendingOperationsMonitor.Running?) {
    // Still there while it goes away.
    var last by remember { mutableStateOf(running) }
    if (running != null) last = running
    AnimatedVisibility(running != null) {
        last?.let {
            WorkText(
                it,
                MaterialTheme.typography.labelMedium,
                Modifier.fillMaxWidth().padding(horizontal = 16.dp).padding(top = 6.dp, bottom = 8.dp),
            )
        }
    }
}

/** On TV, as in the desktop app: the bar is below the text, as wide for everything that runs. */
@Composable
fun WorkStacked(
    running: PendingOperationsMonitor.Running,
    style: TextStyle,
    modifier: Modifier = Modifier,
) {
    val context = LocalContext.current
    val configuration = LocalConfiguration.current
    val density = LocalDensity.current
    val measurer = rememberTextMeasurer()
    val wide =
        remember(configuration, density, style) {
            val widthOf = { text: String, bold: Boolean ->
                measurer.measure(text, if (bold) style.copy(fontWeight = FontWeight.Bold) else style).size.width
            }
            val longest = WorkProgress.longestTexts(context).maxOf { widthOf(it, false) }
            with(density) { (longest + widthOf(WorkProgress.percentOf(1f), true) + 1).toDp() } + TEXT_GAP
        }
    Column(
        modifier = modifier.widthIn(max = wide).fillMaxWidth(),
        verticalArrangement = Arrangement.spacedBy(3.dp),
    ) {
        WorkText(running, style)
        WorkBar(progressOf(running)?.part, Modifier.fillMaxWidth().height(STACKED_HIGH))
    }
}

@Composable
private fun WorkBar(
    part: Float?,
    modifier: Modifier,
) = LoadingBar(modifier, progress = part?.let { { it } })

@Composable
private fun WorkText(
    running: PendingOperationsMonitor.Running,
    style: TextStyle,
    modifier: Modifier = Modifier,
) {
    val progress = progressOf(running)
    Row(modifier = modifier, horizontalArrangement = Arrangement.spacedBy(TEXT_GAP)) {
        Text(
            text = WorkProgress.textOf(LocalContext.current, running.operation, progress),
            modifier = Modifier.weight(1f),
            color = MaterialTheme.colorScheme.onSurfaceVariant,
            maxLines = 1,
            overflow = TextOverflow.Ellipsis,
            style = style,
        )
        progress?.part?.let {
            Text(
                text = WorkProgress.percentOf(it),
                color = MaterialTheme.colorScheme.onSurface,
                fontWeight = FontWeight.Bold,
                maxLines = 1,
                style = style,
            )
        }
    }
}

@Composable
private fun progressOf(running: PendingOperationsMonitor.Running): WorkProgress.Progress? {
    val all by WorkProgress.current.collectAsState()
    // The work ends a moment before it stops being shown: full until then.
    var last by remember(running) { mutableStateOf<WorkProgress.Progress?>(null) }
    val now = running.operation?.let { all[it] }
    if (now != null) last = now
    return now ?: last
}

private val EDGE_HIGH: Dp = 3.dp
private val STACKED_HIGH: Dp = 5.dp
private val TEXT_GAP: Dp = 20.dp
