package com.swordfish.lemuroid.common.graphics

import android.content.Context
import android.util.DisplayMetrics

object GraphicsUtils {
    fun convertDpToPixel(
        dp: Float,
        context: Context,
    ): Float =
        dp * (
            context.resources.displayMetrics.densityDpi
                .toFloat() / DisplayMetrics.DENSITY_DEFAULT
        )
}
