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

#include "immersivemode.h"

#include <cmath>
#include <sstream>
#include <stdexcept>

#include "log.h"

namespace libretrodroid {

static constexpr const char* VERTEX = R"(
        attribute mediump vec2 vPosition;
        attribute mediump vec2 vCoordinate;
        varying mediump vec2 vTexCoord;
        void main() {
            gl_Position = vec4(vPosition, 0.0, 1.0);
            vTexCoord = vCoordinate;
        }
    )";

ShaderSource ImmersiveMode::blendShaderSource() const {
    return { "blend", VERTEX, R"(
        precision mediump float;
        varying mediump vec2 vTexCoord;
        uniform lowp sampler2D texture;
        uniform lowp sampler2D previousPass;
        uniform float blendFactor;

        void main() {
            lowp float margin = -0.125;
            mediump vec2 adjustedCoord = vTexCoord * (1.0 - 2.0 * margin) + margin;
            lowp vec4 currentColor = texture2D(texture, adjustedCoord);
            lowp vec4 prevColor = texture2D(previousPass, vTexCoord);
            gl_FragColor = mix(prevColor, currentColor, blendFactor);
        }
    )" };
}

ShaderSource ImmersiveMode::backgroundShaderSource() const {
    return { "background", VERTEX, R"(
        precision mediump float;
        varying mediump vec2 vTexCoord;
        uniform lowp sampler2D texture;
        uniform vec4 foregroundBounds; // (minX, minY, maxX, maxY)

        void main() {
            mediump vec2 normalizedCoords = (vTexCoord - foregroundBounds.xy) / abs(foregroundBounds.zw - foregroundBounds.xy);
            lowp vec2 speed = abs(foregroundBounds.zw - foregroundBounds.xy);

            mediump vec2 adjustedCoords = vec2(0.0);
            adjustedCoords -= speed * normalizedCoords;
            adjustedCoords += (1.0 + speed) * step(vec2(0.0), normalizedCoords) * normalizedCoords;
            adjustedCoords -= (1.0 - speed) * step(vec2(1.0), normalizedCoords) * (normalizedCoords - 1.0);

            gl_FragColor = texture2D(texture, adjustedCoords);
        }
    )" };
}

void ImmersiveMode::initialize(Graphics& graphics) {
    if (blurred) return;
    blendShader = graphics.createShader(blendShaderSource());
    blurShader = graphics.createShader(blurShaderSource());
    backgroundShader = graphics.createShader(backgroundShaderSource());
    if (!blendShader || !blurShader || !backgroundShader) throw std::runtime_error("Cannot create the shaders of the background");
    const auto target = [&](bool mirrored) { return graphics.createTarget(unsigned(downscaledWidth), unsigned(downscaledHeight), true, mirrored); };
    for (auto& each : blended) each = target(false);
    blurredAcross = target(false);
    blurred = target(true);
}

void ImmersiveMode::renderBackground(
    Graphics& graphics,
    const Graphics::Area& screen,
    const std::array<float, 12>& backgroundVertices,
    const std::array<float, 4>& foregroundBounds,
    const std::array<float, 12>& framebufferVertices,
    const Picture& game
) {
    static constexpr float COORDINATES[12] = { 0, 0, 0, 1, 1, 0, 1, 0, 0, 1, 1, 1 };
    initialize(graphics);

    if (updateIndex == 0) {
        const auto pass = [&](const Shader& shader, const Picture& picture, const Picture* previous, const Picture& target, float x, float y) {
            Graphics::Draw draw;
            draw.shader = &shader;
            draw.vertices = framebufferVertices.data();
            draw.coordinates = COORDINATES;
            draw.picture = &picture;
            draw.previous = previous;
            draw.target = &target;
            draw.values.blendFactor = blendFactor;
            draw.values.direction[0] = x;
            draw.values.direction[1] = y;
            graphics.draw(draw);
        };
        const auto& now = *blended[blendIndex];
        blendIndex = 1 - blendIndex;
        pass(*blendShader, game, blended[blendIndex].get(), now, 0, 0);
        pass(*blurShader, now, nullptr, *blurredAcross, 1.0F / float(downscaledWidth), 0);
        pass(*blurShader, *blurredAcross, nullptr, *blurred, 0, 1.0F / float(downscaledHeight));
    }

    // Let's update the blurred texture every other frame.
    updateIndex = (updateIndex + 1) % blurSkipUpdate;

    Graphics::Draw draw;
    draw.shader = backgroundShader.get();
    draw.vertices = backgroundVertices.data();
    draw.coordinates = COORDINATES;
    draw.picture = blurred.get();
    draw.area = screen;
    for (size_t i = 0; i < foregroundBounds.size(); i++) draw.values.foregroundBounds[i] = foregroundBounds[i];
    graphics.draw(draw);
}

std::vector<float> ImmersiveMode::generateSmoothingWeights(int size, float brightness) {
    std::vector<float> kernel(size);
    float sigma = size / 3.0f;
    float sum = 0.0f;
    int halfSize = size / 2;

    for (int i = 0; i < size; i++) {
        int x = i - halfSize;
        kernel[i] = exp(-(x * x) / (2 * sigma * sigma));
        sum += kernel[i];
    }

    for (int i = 0; i < size; i++) {
        kernel[i] = (kernel[i] / sum) * brightness;
    }

    return kernel;
}

ShaderSource ImmersiveMode::blurShaderSource() const {
    if (blurMaskSize % 2 == 0) {
        LOGE("Error: maskSize should be an odd number!");
        return {};
    }

    std::vector<float> kernel = generateSmoothingWeights(blurMaskSize, sqrt(blurBrightness));

    std::ostringstream result;
    result << R"(
        precision mediump float;
        varying mediump vec2 vTexCoord;
        uniform sampler2D texture;
        uniform vec2 direction;

        void main() {
            lowp vec4 result = vec4(0.0);
            lowp float kernel[)" << blurMaskSize << R"(];

    )";

    for (int i = 0; i < blurMaskSize; i++) {
        result << "            kernel[" << i << "] = " << kernel[i] << ";\n";
    }

    int halfMask = blurMaskSize / 2;
    result << R"(
            for (int i = -)" << halfMask << "; i <= " << halfMask << R"(; i++) {
                lowp vec2 offset = vec2(float(i)) * direction;
                result += texture2D(texture, vTexCoord + offset) * kernel[i + )" << halfMask << R"(];
            }
            gl_FragColor = result;
        }
    )";

    return { "blur", VERTEX, result.str() };
}

} // namespace libretrodroid
