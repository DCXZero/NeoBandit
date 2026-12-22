package com.swordfish.lemuroid.lib.nativelib

/** Lemuroid-S: which shader draws a game, in shared C++ (native/shared/src/video). */
object NativeVideo {
    init {
        SharedNative.load()
    }

    /** In the C++ Shader enum's order. */
    enum class Shader { DEFAULT, CRT, LCD, SHARP, SCALE2X, CUT, CUT2, CUT3 }

    /** A shader with the CUT upscalers' tuning (the rest of their parameters keep their defaults). */
    data class ShaderChoice(
        val shader: Shader,
        val blendMinContrastEdge: Float,
        val blendMaxContrastEdge: Float,
        val blendMaxSharpness: Float,
        val hardEdgesSearchMaxError: Float,
    )

    /**
     * The shader for a game of [systemId] (a SystemID name). [hdQuality]: 0 low, 1 medium, 2 high.
     * [screenFilter]: the setting's value; [hdMode] overrides it. [glsl3]: the GPU has GLSL ES 3.
     */
    fun chooseShader(
        systemId: String,
        hdMode: Boolean,
        hdQuality: Int,
        screenFilter: String,
        glsl3: Boolean,
    ): ShaderChoice {
        val values = nativeChooseShader(systemId, hdMode, hdQuality, screenFilter, glsl3)
        return ShaderChoice(
            shader = Shader.entries.getOrElse(values[0].toInt()) { Shader.DEFAULT },
            blendMinContrastEdge = values[1],
            blendMaxContrastEdge = values[2],
            blendMaxSharpness = values[3],
            hardEdgesSearchMaxError = values[4],
        )
    }

    /**
     * For consoles whose cores can draw bigger pictures than the console's: the sizes it has there, so
     * scanlines and LCD grids follow the console's pixels. Empty for the others.
     */
    fun consoleSizes(systemId: String): String = nativeConsoleSizes(systemId)

    @JvmStatic private external fun nativeConsoleSizes(systemId: String): String

    @JvmStatic private external fun nativeChooseShader(
        systemId: String,
        hdMode: Boolean,
        hdQuality: Int,
        screenFilter: String,
        glsl3: Boolean,
    ): FloatArray
}
