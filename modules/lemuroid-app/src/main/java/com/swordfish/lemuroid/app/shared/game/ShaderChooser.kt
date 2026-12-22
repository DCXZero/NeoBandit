package com.swordfish.lemuroid.app.shared.game

import android.content.Context
import com.swordfish.lemuroid.app.shared.settings.HDModeQuality
import com.swordfish.lemuroid.app.utils.android.getGLSLVersion
import com.swordfish.lemuroid.lib.library.GameSystem
import com.swordfish.lemuroid.lib.nativelib.NativeVideo
import com.swordfish.libretrodroid.ShaderConfig
import timber.log.Timber

/** The shader for a game. The rules are in shared C++ (NativeVideo); this maps them to LibretroDroid's. */
object ShaderChooser {
    fun getShaderForSystem(
        context: Context,
        hdMode: Boolean,
        requestedHdModeQuality: HDModeQuality,
        screenFilter: String,
        system: GameSystem,
    ): ShaderConfig {
        Timber.i(
            "Choosing shader for this config: screenFilter= $screenFilter hdMode=$hdMode hdModeQuality=$requestedHdModeQuality",
        )
        val choice =
            NativeVideo.chooseShader(
                systemId = system.id.name,
                hdMode = hdMode,
                hdQuality = requestedHdModeQuality.ordinal,
                screenFilter = screenFilter,
                glsl3 = context.getGLSLVersion() >= 3,
            )
        return when (choice.shader) {
            NativeVideo.Shader.DEFAULT -> {
                ShaderConfig.Default
            }

            NativeVideo.Shader.CRT -> {
                ShaderConfig.CRT(NativeVideo.consoleSizes(system.id.name))
            }

            NativeVideo.Shader.LCD -> {
                ShaderConfig.LCD(NativeVideo.consoleSizes(system.id.name))
            }

            NativeVideo.Shader.SHARP -> {
                ShaderConfig.Sharp
            }

            NativeVideo.Shader.SCALE2X -> {
                ShaderConfig.Scale2x
            }

            NativeVideo.Shader.CUT -> {
                ShaderConfig.CUT(
                    blendMinContrastEdge = choice.blendMinContrastEdge,
                    blendMaxContrastEdge = choice.blendMaxContrastEdge,
                    blendMaxSharpness = choice.blendMaxSharpness,
                )
            }

            NativeVideo.Shader.CUT2 -> {
                ShaderConfig.CUT2(
                    blendMinContrastEdge = choice.blendMinContrastEdge,
                    blendMaxContrastEdge = choice.blendMaxContrastEdge,
                    blendMaxSharpness = choice.blendMaxSharpness,
                    hardEdgesSearchMaxError = choice.hardEdgesSearchMaxError,
                )
            }

            NativeVideo.Shader.CUT3 -> {
                ShaderConfig.CUT3(
                    blendMinContrastEdge = choice.blendMinContrastEdge,
                    blendMaxContrastEdge = choice.blendMaxContrastEdge,
                    blendMaxSharpness = choice.blendMaxSharpness,
                    hardEdgesSearchMaxError = choice.hardEdgesSearchMaxError,
                )
            }
        }
    }
}
