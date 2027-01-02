package com.swordfish.lemuroid.app.shared.game

import android.os.SystemClock
import androidx.annotation.DrawableRes
import com.swordfish.lemuroid.R

/** NeoBandit: what the player is told over the game. */
data class GameMessage(
    val text: String,
    @DrawableRes val icon: Int = R.drawable.ic_warning,
    /** The same text again is another message. */
    val since: Long = SystemClock.elapsedRealtime(),
) {
    val isProblem get() = icon == R.drawable.ic_warning

    /** For how long it's there, in milliseconds, as on desktop (timeToRead): long ones take longer to read. */
    val timeToRead get() = if (text.length > LONG_TEXT || '\n' in text) LONG_MS else SHORT_MS

    private companion object {
        const val LONG_TEXT = 60
        const val SHORT_MS = 3000L
        const val LONG_MS = 6000L
    }
}
