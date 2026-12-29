package com.swordfish.lemuroid.lib.nativelib

/**
 * NeoBandit: how the loading animation moves and looks, the same in every UI, from shared C++
 * (native/shared/src/loading). The app draws it.
 */
object NativeLoading {
    init {
        SharedNative.load()
    }

    /** The size of the array that [at] fills. */
    const val VALUES = 8

    /** The sizes of its parts, for a head this wide: 1. */
    class Shape(
        values: FloatArray,
    ) {
        val headHigh = values[0]
        val gap = values[1]
        val barHigh = values[2]
        val eyes = floatArrayOf(values[3], values[4])
        val eyeTop = values[5]
        val eyeWide = values[6]
        val eyeHigh = values[7]
        val turnX = values[8]
        val turnY = values[9]

        /** How far the light's glow goes, for a bar this high: 1. */
        val glowFar = values[10]

        /** How far around the light each glow is, and how solid; the nearest first. */
        val glows = (GLOWS until values.size step 2).map { values[it] to values[it + 1] }

        val high = headHigh + gap + barHigh
    }

    fun shape(onLight: Boolean) = Shape(nativeShape(onLight))

    /** The light's colors, at the bar's left and right. */
    fun colors(onLight: Boolean) = intArrayOf(nativeColor(false, onLight), nativeColor(true, onLight))

    /** In [out]: the light's left and right, the head's x and y, the eyes' x and y, the head's turn, how open the eyes are. */
    fun at(
        seconds: Double,
        out: FloatArray,
    ) = nativeAt(seconds, out)

    private const val GLOWS = 11

    @JvmStatic private external fun nativeAt(
        seconds: Double,
        out: FloatArray,
    )

    @JvmStatic private external fun nativeShape(onLight: Boolean): FloatArray

    @JvmStatic private external fun nativeColor(
        last: Boolean,
        onLight: Boolean,
    ): Int
}
