package com.swordfish.lemuroid.app.shared.loading

import android.content.res.Resources
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Shader
import android.os.SystemClock
import androidx.core.graphics.scale
import androidx.core.graphics.withTranslation
import com.swordfish.lemuroid.R
import com.swordfish.lemuroid.lib.nativelib.NativeLoading
import kotlin.math.min
import kotlin.math.roundToInt

/**
 * NeoBandit: draws the loading animation, for views and Compose: the raccoon looks around over a glass bar with
 * a light that flows from side to side. As on desktop (loadingbar.cpp and Ui::drawLoading).
 */
class LoadingPainter(
    private val resources: Resources,
    dark: Boolean,
) {
    private val shape = NativeLoading.shape(onLight = !dark)
    private val colors = NativeLoading.colors(onLight = !dark).map { it or OPAQUE }.toIntArray()
    private val moment = FloatArray(NativeLoading.VALUES)
    private val light = Paint(Paint.ANTI_ALIAS_FLAG)
    private val shine = Paint(Paint.ANTI_ALIAS_FLAG)
    private val eye = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.WHITE }
    private val picture = Paint(Paint.FILTER_BITMAP_FLAG or Paint.ANTI_ALIAS_FLAG)
    private val track =
        Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = if (dark) Color.argb(28, 255, 255, 255) else Color.argb(26, 0, 0, 0)
        }
    private val box = RectF()
    private var head: Bitmap? = null
    private var barSize = 0f to 0f

    /** How high the raccoon and its bar are, for one this wide. */
    fun highOf(size: Float) = size * shape.high

    /** How far the glow of a bar this high goes. */
    fun glowOf(barHigh: Float) = barHigh * shape.glowFar

    /** The room that the raccoon needs around it. */
    fun aroundOf(size: Float) = glowOf(size * shape.barHigh)

    /** From the corner of [canvas]. [done]: from 0 to 1, when it's known: the bar shows it. */
    fun drawRaccoon(
        canvas: Canvas,
        size: Float,
        done: Float? = null,
        mirrored: Boolean = false,
    ) {
        NativeLoading.at(now(), moment)
        canvas.withTranslation(size * moment[2], size * moment[3]) {
            rotate(moment[6], size * shape.turnX, size * shape.turnY)
            box.set(0f, 0f, size, size * shape.headHigh)
            drawBitmap(headFor(size.roundToInt().coerceAtLeast(1)), null, box, picture)
            for (left in shape.eyes) {
                val x = size * (left + moment[4])
                val y = size * (shape.eyeTop + moment[5])
                val wide = size * shape.eyeWide
                val high = size * shape.eyeHigh * moment[7]
                drawOval(x - wide, y - high, x + wide, y + high, eye)
            }
        }
        canvas.withTranslation(0f, size * (shape.headHigh + shape.gap)) {
            drawBar(this, size, size * shape.barHigh, done, mirrored)
        }
    }

    /** From the corner of [canvas]. [done]: from 0 to 1, when it's known; it doesn't move then. */
    fun drawBar(
        canvas: Canvas,
        wide: Float,
        high: Float,
        done: Float?,
        mirrored: Boolean = false,
    ) {
        if (done == null) {
            NativeLoading.at(now(), moment)
            drawBar(canvas, wide, high, moment[0], moment[1])
        } else {
            drawBar(canvas, wide, high, if (mirrored) 1 - done else 0f, if (mirrored) 1f else done)
        }
    }

    private fun drawBar(
        canvas: Canvas,
        wide: Float,
        high: Float,
        left: Float,
        right: Float,
    ) {
        if (barSize != wide to high) {
            barSize = wide to high
            light.shader = LinearGradient(0f, 0f, wide, 0f, colors[0], colors[1], Shader.TileMode.CLAMP)
            shine.shader =
                LinearGradient(
                    0f,
                    high * SHINE_TOP,
                    0f,
                    high * SHINE_BOTTOM,
                    Color.argb(166, 255, 255, 255),
                    Color.argb(32, 255, 255, 255),
                    Shader.TileMode.CLAMP,
                )
        }
        box.set(0f, 0f, wide, high)
        drawPill(canvas, track)
        if (right <= left) return
        val from = min(wide * left, wide - high)
        val to = maxOf(wide * right, from + high)
        for ((away, opacity) in shape.glows.asReversed()) {
            box.set(from - away * high, -away * high, to + away * high, high + away * high)
            light.alpha = (opacity * 255).roundToInt()
            drawPill(canvas, light)
        }
        light.alpha = 255
        box.set(from, 0f, to, high)
        drawPill(canvas, light)
        // As if it was made of glass.
        box.set(from + high * SHINE_SIDE, high * SHINE_TOP, to - high * SHINE_SIDE, high * SHINE_BOTTOM)
        drawPill(canvas, shine)
    }

    private fun drawPill(
        canvas: Canvas,
        paint: Paint,
    ) {
        val round = min(box.width(), box.height()) / 2
        canvas.drawRoundRect(box, round, round, paint)
    }

    /** As wide as it's drawn: made smaller only once, it's sharp. */
    private fun headFor(wide: Int): Bitmap {
        head?.takeIf { it.width == wide }?.let { return it }
        val options = BitmapFactory.Options().apply { inScaled = false }
        val whole = BitmapFactory.decodeResource(resources, R.drawable.loading_head, options)
        return whole.scale(wide, (wide * shape.headHigh).roundToInt().coerceAtLeast(1)).also { head = it }
    }

    private companion object {
        const val OPAQUE = 0xFF000000.toInt()
        const val SHINE_TOP = 0.08f
        const val SHINE_BOTTOM = 0.52f
        const val SHINE_SIDE = 0.12f

        fun now() = SystemClock.uptimeMillis() / 1000.0
    }
}
