// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S, based on Lemuroid by Filippo Scognamiglio (ShaderChooser.kt).
#pragma once

#include <string>

/** Which shader draws a game: the video filter the user picked, "Auto" per system, or HD mode. */
namespace lemuroid::video {

enum class Shader { Default, CRT, LCD, Sharp, Scale2x, CUT, CUT2, CUT3 };

enum class HdQuality { Low, Medium, High };

/** A shader with the CUT upscalers' tuning (the rest of their parameters keep their defaults). */
struct ShaderChoice {
    Shader shader = Shader::Default;
    float blendMinContrastEdge = 0;
    float blendMaxContrastEdge = 0;
    float blendMaxSharpness = 0;
    float hardEdgesSearchMaxError = 0; // CUT2 and CUT3
};

/** The filter "Auto" uses for [systemId] (a SystemID name, e.g. "NES"). */
Shader autoFilter(const std::string& systemId);

/**
 * For consoles whose cores can draw bigger pictures than the console's: the sizes it has there
 * ("256x384,512x192"), so scanlines and LCD grids follow the console's pixels. Empty for the others.
 */
std::string consoleSizes(const std::string& systemId);

/**
 * The shader for a game. [screenFilter] is the setting's value ("auto", "crt", "lcd", "smooth",
 * "sharp", "scale2x"); [hdMode] overrides it. Without GLSL ES 3 ([glsl3] false) HD mode is always
 * low quality.
 */
ShaderChoice chooseShader(const std::string& systemId, bool hdMode, HdQuality quality,
                          const std::string& screenFilter, bool glsl3);

} // namespace lemuroid::video
