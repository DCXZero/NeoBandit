package com.swordfish.lemuroid.app.shared.notices

import android.content.Context
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.widget.Toast
import androidx.annotation.StringRes
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.tween
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawing
import androidx.compose.foundation.layout.windowInsetsPadding
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.semantics.LiveRegionMode
import androidx.compose.ui.semantics.liveRegion
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.lifecycle.compose.LifecycleStartEffect
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.app.mobile.feature.game.MessagePanel
import com.swordfish.lemuroid.app.shared.game.GameMessage
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import java.util.concurrent.atomic.AtomicInteger

/** NeoBandit: what the user is told outside of the games, with the look of the messages over them. */
object AppNotices {
    internal val current = MutableStateFlow<GameMessage?>(null)
    internal val screens = AtomicInteger()

    /** On the app's screen, or as the system's where the app has none. */
    fun show(
        context: Context,
        text: String,
        problem: Boolean = false,
    ) {
        if (showInApp(text, problem)) return
        val appContext = context.applicationContext
        Handler(Looper.getMainLooper()).post { Toast.makeText(appContext, text, Toast.LENGTH_LONG).show() }
    }

    fun show(
        context: Context,
        @StringRes text: Int,
        problem: Boolean = false,
    ) = show(context, context.getString(text), problem)

    /** False: the app isn't on the screen. */
    fun showInApp(
        text: String,
        problem: Boolean = false,
    ): Boolean {
        if (screens.get() == 0) return false
        current.value = GameMessage(text, if (problem) R.drawable.ic_warning else R.drawable.ic_info)
        return true
    }
}

/** Over a whole screen, in its bottom left corner; [bottom]: above what's there. */
@Composable
fun NoticeLayer(
    bottom: Dp = 0.dp,
    start: Dp = 0.dp,
) {
    LifecycleStartEffect(Unit) {
        AppNotices.screens.incrementAndGet()
        onStopOrDispose { AppNotices.screens.decrementAndGet() }
    }
    val newest by AppNotices.current.collectAsState()
    // Not one from before, when the screen it was on is gone.
    val notice = newest?.takeIf { it.timeLeft() > 0 }
    LaunchedEffect(notice) {
        val shown = notice ?: return@LaunchedEffect
        delay(shown.timeLeft())
        AppNotices.current.compareAndSet(shown, null)
    }
    // Still there while it fades out.
    var last by remember { mutableStateOf(notice) }
    if (notice != null) last = notice
    Box(
        modifier =
            Modifier
                .fillMaxSize()
                .then(if (bottom > 0.dp) Modifier else Modifier.windowInsetsPadding(WindowInsets.safeDrawing))
                .padding(bottom = bottom, start = start)
                .padding(8.dp),
        contentAlignment = Alignment.BottomStart,
    ) {
        AnimatedVisibility(notice != null, enter = fadeIn(tween(FADE_IN_MS)), exit = fadeOut(tween(FADE_OUT_MS))) {
            last?.let { MessagePanel(it, Modifier.semantics { liveRegion = LiveRegionMode.Polite }) }
        }
    }
}

private fun GameMessage.timeLeft(): Long =
    since + (if (text.length > LONG_TEXT) LONG_MS else SHORT_MS) - SystemClock.elapsedRealtime()

private const val LONG_TEXT = 60
private const val SHORT_MS = 3000L
private const val LONG_MS = 6000L
private const val FADE_IN_MS = 100
private const val FADE_OUT_MS = 300
