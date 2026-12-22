package com.swordfish.touchinput.radial

import android.content.Context
import android.os.Build
import android.os.VibrationEffect
import android.os.Vibrator
import android.os.VibratorManager
import androidx.annotation.RequiresApi
import java.util.concurrent.Executors

/**
 * Lemuroid-S: the touch controls' vibration: a click when something is pressed, a lighter tick when
 * it's let go. On its own thread: asking the system to vibrate can take a while. Android 8+.
 */
internal class TouchVibrator(
    context: Context,
) : AutoCloseable {
    private val vibrator: Vibrator? =
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            context.getSystemService(VibratorManager::class.java)?.defaultVibrator
        } else {
            @Suppress("DEPRECATION")
            context.getSystemService(Context.VIBRATOR_SERVICE) as? Vibrator
        }
    private val thread = Executors.newSingleThreadExecutor { Thread(it, "TouchVibrator") }

    fun press() = vibrate(strong = true)

    fun release() = vibrate(strong = false)

    private fun vibrate(strong: Boolean) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.O || thread.isShutdown) return
        thread.execute { runCatching { vibrator?.vibrate(effect(strong)) } }
    }

    @RequiresApi(Build.VERSION_CODES.O)
    private fun effect(strong: Boolean): VibrationEffect =
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            VibrationEffect.createPredefined(
                if (strong) VibrationEffect.EFFECT_CLICK else VibrationEffect.EFFECT_TICK,
            )
        } else {
            VibrationEffect.createOneShot(if (strong) 30L else 15L, VibrationEffect.DEFAULT_AMPLITUDE)
        }

    override fun close() = thread.shutdown()
}
