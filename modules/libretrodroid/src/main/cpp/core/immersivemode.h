/*
 *     Copyright (C) 2025  Filippo Scognamiglio
 *
 *     This program is free software: you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation, either version 3 of the License, or
 *     (at your option) any later version.
 *
 *     This program is distributed in the hope that it will be useful,
 *     but WITHOUT ANY WARRANTY; without even the implied warranty of
 *     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *     GNU General Public License for more details.
 *
 *     You should have received a copy of the GNU General Public License
 *     along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
#ifndef LIBRETRODROID_IMMERSIVEMODE_H
#define LIBRETRODROID_IMMERSIVEMODE_H

#include <string>
#include <array>
#include <vector>
#include <memory>

#include "graphics/graphics.h"

namespace libretrodroid {

class ImmersiveMode {
public:
    struct Config {
        Config(
            int downscaledWidth = 8,
            int downscaledHeight = 8,
            int blurMaskSize = 5,
            float blurBrightness = 0.5F,
            int blurSkipUpdate = 2,
            float blendFactor = 0.1F
        ) :
            downscaledWidth(downscaledWidth),
            downscaledHeight(downscaledHeight),
            blurMaskSize(blurMaskSize),
            blurBrightness(blurBrightness),
            blurSkipUpdate(blurSkipUpdate),
            blendFactor(blendFactor)
        {}

        int downscaledWidth;
        int downscaledHeight;
        int blurMaskSize;
        float blurBrightness;
        int blurSkipUpdate;
        float blendFactor;
    };

    explicit ImmersiveMode(const Config& config = Config()) :
        downscaledWidth(config.downscaledWidth),
        downscaledHeight(config.downscaledHeight),
        blurMaskSize(config.blurMaskSize),
        blurBrightness(config.blurBrightness),
        blurSkipUpdate(config.blurSkipUpdate > 0 ? config.blurSkipUpdate : 1),
        blendFactor(config.blendFactor)
    {}

    void renderBackground(
        Graphics& graphics,
        const Graphics::Area& screen,
        const std::array<float, 12>& backgroundVertices,
        const std::array<float, 4>& foregroundBounds,
        const std::array<float, 12>& framebufferVertices,
        const Picture& game
    );

    /** Its shaders: "blend", "blur" and "background". */
    ShaderSource blendShaderSource() const;
    ShaderSource blurShaderSource() const;
    ShaderSource backgroundShaderSource() const;

private:
    static std::vector<float> generateSmoothingWeights(int size, float brightness);
    void initialize(Graphics& graphics);

    int downscaledWidth;
    int downscaledHeight;
    int blurMaskSize;
    float blurBrightness;
    int blurSkipUpdate;
    float blendFactor;

    std::unique_ptr<Shader> blendShader, blurShader, backgroundShader;
    /** The game's colors mixed with those before, in turns; then blurred across, and down. */
    std::array<std::unique_ptr<Picture>, 2> blended;
    std::unique_ptr<Picture> blurredAcross, blurred;
    int blendIndex = 0;
    int updateIndex = 0;
};

} // libretrodroid

#endif //LIBRETRODROID_IMMERSIVEMODE_H
