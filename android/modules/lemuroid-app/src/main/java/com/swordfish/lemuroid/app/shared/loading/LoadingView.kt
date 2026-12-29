package com.swordfish.lemuroid.app.shared.loading

import android.content.Context
import android.content.res.Configuration
import android.graphics.Canvas
import android.util.AttributeSet
import android.view.View
import androidx.core.graphics.withTranslation
import kotlin.math.ceil

/** NeoBandit: the loading animation where there's no Compose. */
class LoadingView
    @JvmOverloads
    constructor(
        context: Context,
        attributes: AttributeSet? = null,
        dark: Boolean = context.resources.configuration.isNight(),
    ) : View(context, attributes) {
        private val painter = LoadingPainter(resources, dark)
        private val size = LARGE_LOADING * resources.displayMetrics.density
        private val around = painter.aroundOf(size)

        override fun onMeasure(
            widthMeasureSpec: Int,
            heightMeasureSpec: Int,
        ) = setMeasuredDimension(ceil(size + 2 * around).toInt(), ceil(painter.highOf(size) + 2 * around).toInt())

        override fun onDraw(canvas: Canvas) {
            canvas.withTranslation(around, around) { painter.drawRaccoon(this, size) }
            postInvalidateOnAnimation()
        }
    }

private fun Configuration.isNight() = uiMode and Configuration.UI_MODE_NIGHT_MASK == Configuration.UI_MODE_NIGHT_YES
