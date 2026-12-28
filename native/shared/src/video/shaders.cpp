// SPDX-License-Identifier: GPL-3.0-or-later

#include "shaders.h"

#include <map>

namespace lemuroid::video {

namespace {

/** How a system's picture is upscaled in HD mode. */
enum class Kind { Mobile8, Mobile16, Bits8, Bits16, Bits32, Modern };

struct SystemShaders {
    Shader autoFilter;
    Kind hd;
};

const std::map<std::string, SystemShaders>& systems() {
    // Home consoles of the CRT era get scanlines, handhelds the LCD pixel grid. The newer ones have
    // too many pixels for either, and PC monitors showed no gaps between the lines of DOS games (each
    // was drawn twice): they're sharp. Vectrex's vector lines look best smooth.
    static const std::map<std::string, SystemShaders> table = {
        {"GBA", {Shader::LCD, Kind::Mobile16}},
        {"GBC", {Shader::LCD, Kind::Mobile8}},
        {"GB", {Shader::LCD, Kind::Mobile8}},
        {"N64", {Shader::CRT, Kind::Bits32}},
        {"GENESIS", {Shader::CRT, Kind::Bits16}},
        {"SEGACD", {Shader::CRT, Kind::Bits16}},
        {"NES", {Shader::CRT, Kind::Bits8}},
        {"SNES", {Shader::CRT, Kind::Bits16}},
        {"FBNEO", {Shader::CRT, Kind::Bits32}},
        {"SMS", {Shader::CRT, Kind::Bits8}},
        {"PSP", {Shader::Sharp, Kind::Modern}},
        {"NDS", {Shader::LCD, Kind::Bits32}},
        {"GG", {Shader::LCD, Kind::Mobile8}},
        {"ATARI2600", {Shader::CRT, Kind::Bits8}},
        {"PSX", {Shader::CRT, Kind::Bits32}},
        {"MAME2003PLUS", {Shader::CRT, Kind::Bits32}},
        {"ATARI7800", {Shader::CRT, Kind::Bits8}},
        {"PC_ENGINE", {Shader::CRT, Kind::Bits16}},
        {"LYNX", {Shader::LCD, Kind::Mobile8}},
        {"DOS", {Shader::Sharp, Kind::Bits32}},
        {"NGP", {Shader::LCD, Kind::Mobile8}},
        {"NGC", {Shader::LCD, Kind::Mobile8}},
        {"WS", {Shader::LCD, Kind::Mobile16}},
        {"WSC", {Shader::LCD, Kind::Mobile16}},
        {"NINTENDO_3DS", {Shader::Sharp, Kind::Modern}},
        {"SG1000", {Shader::CRT, Kind::Bits8}},
        {"SEGA32X", {Shader::CRT, Kind::Bits32}},
        {"ATARI5200", {Shader::CRT, Kind::Bits8}},
        {"DREAMCAST", {Shader::Sharp, Kind::Modern}},
        {"NEOGEOCD", {Shader::CRT, Kind::Bits32}},
        {"VIRTUALBOY", {Shader::Sharp, Kind::Mobile8}},
        {"POKEMINI", {Shader::LCD, Kind::Mobile8}},
        {"VECTREX", {Shader::Default, Kind::Modern}},
        {"COLECOVISION", {Shader::CRT, Kind::Bits8}},
        {"INTELLIVISION", {Shader::CRT, Kind::Bits8}},
    };
    return table;
}

ShaderChoice cut(float minContrast, float maxContrast, float maxSharpness) {
    return {Shader::CUT, minContrast, maxContrast, maxSharpness, 0};
}

ShaderChoice cut23(Shader shader, float minContrast, float maxContrast, float maxSharpness, float maxError) {
    return {shader, minContrast, maxContrast, maxSharpness, maxError};
}

ShaderChoice hdShader(Kind kind, HdQuality quality) {
    switch (quality) {
    case HdQuality::Low:
        switch (kind) {
        case Kind::Mobile8: return cut(0.00f, 0.50f, 0.85f);
        case Kind::Bits8: return cut(0.00f, 0.50f, 0.75f);
        case Kind::Mobile16: return cut(0.10f, 0.60f, 0.85f);
        case Kind::Bits16: return cut(0.10f, 0.60f, 0.75f);
        case Kind::Bits32: return cut(0.25f, 0.75f, 0.75f);
        case Kind::Modern: return cut(0.25f, 0.75f, 0.50f);
        }
        break;
    case HdQuality::Medium:
        switch (kind) {
        case Kind::Mobile8:
        case Kind::Bits8: return cut23(Shader::CUT2, 0.00f, 0.30f, 0.75f, 0.50f);
        case Kind::Mobile16: return cut23(Shader::CUT2, 0.10f, 0.50f, 0.75f, 0.75f);
        case Kind::Bits16:
        case Kind::Bits32: return cut23(Shader::CUT2, 0.10f, 0.50f, 0.75f, 0.25f);
        case Kind::Modern: return cut23(Shader::CUT2, 0.10f, 0.50f, 0.50f, 0.25f);
        }
        break;
    case HdQuality::High:
        switch (kind) {
        case Kind::Mobile8:
        case Kind::Bits8: return cut23(Shader::CUT3, 0.00f, 0.30f, 0.75f, 0.50f);
        default: return cut23(Shader::CUT3, 0.10f, 0.50f, 0.75f, 0.25f);
        }
    }
    return {};
}

} // namespace

std::string consoleSizes(const std::string& systemId) {
    // Televisions showed 240 lines (twice as many in Dreamcast and some PlayStation menus, but no
    // scanlines are visible then: 240 looks right for them too).
    static const std::map<std::string, std::string> sizes = {
        {"PSX", "320x240"},
        {"N64", "320x240"},
        {"DREAMCAST", "320x240"},
        {"DOS", "320x200"},
        {"PSP", "480x272"},
        // One screen over the other, side by side, only one.
        {"NDS", "256x384,512x192,256x192"},
        {"NINTENDO_3DS", "400x480,720x240,400x240"},
    };
    const auto found = sizes.find(systemId);
    return found == sizes.end() ? "" : found->second;
}

Shader autoFilter(const std::string& systemId) {
    auto found = systems().find(systemId);
    return found != systems().end() ? found->second.autoFilter : Shader::Default;
}

ShaderChoice chooseShader(const std::string& systemId, bool hdMode, HdQuality quality,
                          const std::string& screenFilter, bool glsl3) {
    if (hdMode) {
        auto found = systems().find(systemId);
        Kind kind = found != systems().end() ? found->second.hd : Kind::Modern;
        return hdShader(kind, glsl3 ? quality : HdQuality::Low);
    }
    ShaderChoice choice;
    if (screenFilter == "crt") choice.shader = Shader::CRT;
    else if (screenFilter == "lcd") choice.shader = Shader::LCD;
    else if (screenFilter == "smooth") choice.shader = Shader::Default;
    else if (screenFilter == "sharp") choice.shader = Shader::Sharp;
    else if (screenFilter == "scale2x") choice.shader = Shader::Scale2x;
    else choice.shader = autoFilter(systemId);
    return choice;
}

} // namespace lemuroid::video
