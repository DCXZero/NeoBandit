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
}
