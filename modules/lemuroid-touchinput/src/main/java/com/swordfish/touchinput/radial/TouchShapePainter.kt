package com.swordfish.touchinput.radial

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BlurMaskFilter
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RadialGradient
import android.graphics.Shader
import android.graphics.Typeface
import androidx.appcompat.content.res.AppCompatResources
import com.swordfish.touchinput.controller.R
import kotlin.math.ceil
import kotlin.math.roundToInt

/**
 * Lemuroid-S: draws the touch controls' shapes (touch/skin.h) on Android's canvas. Shadows and icons
 * are drawn once, as one-channel pictures, and tinted when used, so a redraw is only a few dozen
 * simple operations for the GPU.
 */
internal class TouchShapePainter(
    private val context: Context,
) {
    /** A picture of an icon, or of a shadow ([icon] 0). */
    private class Mask(
        val icon: Int,
        val width: Int,
        val height: Int,
        val radius: Float,
        val blur: Float,
        val bitmap: Bitmap,
    )

    private class Halo(
        val radius: Float,
        val blur: Float,
        val color: Int,
        val shader: Shader,
    )

    // Lists: there are only a handful of each, and looking through them makes no garbage.
    private val masks = ArrayList<Mask>()
    private val halos = ArrayList<Halo>()
    private val fill = Paint(Paint.ANTI_ALIAS_FLAG)
    private val line = Paint(Paint.ANTI_ALIAS_FLAG).apply { strokeCap = Paint.Cap.ROUND }
    private val picture = Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
    private val halo = Paint(Paint.ANTI_ALIAS_FLAG)
    private val text =
        Paint(Paint.ANTI_ALIAS_FLAG).apply {
            typeface = Typeface.DEFAULT_BOLD
            textAlign = Paint.Align.CENTER
        }

    /** The sizes changed: what was drawn for the old ones is let go. */
    fun clear() {
        masks.clear()
        halos.clear()
    }

    fun draw(
        canvas: Canvas,
        count: Int,
        floats: FloatArray,
        ints: IntArray,
        labels: Array<String>,
    ) {
        for (i in 0 until count) {
            val f = i * FLOATS
            val n = i * INTS
            val left = floats[f]
            val top = floats[f + 1]
            val right = floats[f + 2]
            val bottom = floats[f + 3]
            val radius = floats[f + 4]
            val blur = floats[f + 5]
            val color = ints[n + 1]
            val asset = ints[n + 2]
            when (ints[n]) {
                FILL -> {
                    fill.color = color
                    if (radius > 0f) {
                        canvas.drawRoundRect(left, top, right, bottom, radius, radius, fill)
                    } else {
                        canvas.drawRect(left, top, right, bottom, fill)
                    }
                }

                SHADOW -> {
                    if (radius > 0f) {
                        val mask = shadow((right - left).roundToInt(), (bottom - top).roundToInt(), radius, blur)
                        val padding = ceil(blur)
                        picture.color = color
                        canvas.drawBitmap(mask, left - padding, top - padding, picture)
                    } else {
                        // The panels': as large as half the screen, and their edges are the screen's.
                        fill.color = color
                        canvas.drawRect(left, top, right, bottom, fill)
                    }
                }

                CAPSULE -> {
                    line.color = color
                    line.strokeWidth = radius * 2
                    canvas.drawLine(left, top, right, bottom, line)
                }

                HALO -> {
                    halo.shader = light(radius, blur, color)
                    val x = (left + right) / 2
                    val y = (top + bottom) / 2
                    canvas.translate(x, y)
                    canvas.drawCircle(0f, 0f, radius + blur, halo)
                    canvas.translate(-x, -y)
                }

                ICON -> {
                    val mask = icon(asset, (right - left).roundToInt()) ?: continue
                    picture.color = color
                    canvas.drawBitmap(mask, left, top, picture)
                }

                LABEL -> {
                    text.color = color
                    text.textSize = radius
                    val baseline = (top + bottom) / 2 - (text.ascent() + text.descent()) / 2
                    canvas.drawText(labels.getOrNull(asset) ?: continue, (left + right) / 2, baseline, text)
                }
            }
        }
    }

    private fun shadow(
        width: Int,
        height: Int,
        radius: Float,
        blur: Float,
    ): Bitmap {
        for (i in masks.indices) {
            val mask = masks[i]
            if (mask.icon == 0 && mask.width == width && mask.height == height && mask.radius == radius &&
                mask.blur == blur
            ) {
                return mask.bitmap
            }
        }
        val padding = ceil(blur)
        val size = 2 * padding.toInt()
        val bitmap =
            Bitmap.createBitmap(width.coerceAtLeast(1) + size, height.coerceAtLeast(1) + size, Bitmap.Config.ALPHA_8)
        val paint = Paint(Paint.ANTI_ALIAS_FLAG)
        if (blur > 0f) paint.maskFilter = BlurMaskFilter(blur, BlurMaskFilter.Blur.NORMAL)
        Canvas(bitmap).drawRoundRect(padding, padding, padding + width, padding + height, radius, radius, paint)
        masks += Mask(0, width, height, radius, blur, bitmap)
        return bitmap
    }

    private fun icon(
        icon: Int,
        size: Int,
    ): Bitmap? {
        val resource = ICONS.getOrNull(icon) ?: return null
        if (size <= 0) return null
        for (i in masks.indices) {
            val mask = masks[i]
            if (mask.icon == icon && mask.width == size) return mask.bitmap
        }
        val drawable = AppCompatResources.getDrawable(context, resource) ?: return null
        val drawn = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888)
        drawable.setBounds(0, 0, size, size)
        drawable.draw(Canvas(drawn))
        val bitmap = drawn.extractAlpha()
        drawn.recycle()
        masks += Mask(icon, size, size, 0f, 0f, bitmap)
        return bitmap
    }

    /** Strongest at the button's edge ([radius]), fading in just inside it and out over [blur]. */
    private fun light(
        radius: Float,
        blur: Float,
        color: Int,
    ): Shader {
        for (i in halos.indices) {
            val halo = halos[i]
            if (halo.radius == radius && halo.blur == blur && halo.color == color) return halo.shader
        }
        val edge = radius / (radius + blur)
        val clear = Color.TRANSPARENT
        val shader =
            RadialGradient(
                0f,
                0f,
                radius + blur,
                intArrayOf(clear, clear, color, clear),
                floatArrayOf(0f, edge * 0.85f, edge, 1f),
                Shader.TileMode.CLAMP,
            )
        halos += Halo(radius, blur, color, shader)
        return shader
    }

    companion object {
        /** Values per shape. */
        const val FLOATS = 6
        const val INTS = 3

        // Shape::Kind in touch/skin.h.
        private const val FILL = 0
        private const val SHADOW = 1
        private const val CAPSULE = 2
        private const val HALO = 3
        private const val ICON = 4
        private const val LABEL = 5

        /** In the order of the Icon enum in touch/layout.h. */
        private val ICONS =
            arrayOf(
                null,
                R.drawable.direction_up,
                R.drawable.direction_down,
                R.drawable.direction_left,
                R.drawable.direction_right,
                R.drawable.direction_alt_foreground_up,
                R.drawable.direction_alt_foreground_down,
                R.drawable.direction_alt_foreground_left,
                R.drawable.direction_alt_foreground_right,
                R.drawable.button_start,
                R.drawable.button_select,
                R.drawable.button_coin,
                R.drawable.button_menu,
                R.drawable.button_fast_forward,
                R.drawable.button_turbo,
                R.drawable.button_keypad,
                R.drawable.button_keyboard,
                R.drawable.button_mic,
                R.drawable.button_close_screen,
                R.drawable.psx_cross,
                R.drawable.psx_circle,
                R.drawable.psx_square,
                R.drawable.psx_triangle,
            )
    }
}
