/*
 *     Copyright (C) 2019  Filippo Scognamiglio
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

#include "video.h"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <stdexcept>

#include "libretro.h"
#include "log.h"

namespace libretrodroid {

Video::Video(
    Graphics& graphics,
    RenderingOptions renderingOptions,
    ShaderManager::Config shaderConfig,
    bool bottomLeftOrigin,
    float rotation,
    bool skipDuplicateFrames,
    bool immersiveModeEnabled,
    Rect viewportRect,
    ImmersiveMode::Config immersiveModeConfig,
    unsigned int viewportAlignment
) :
    graphics(graphics),
    requestedShaderConfig(std::move(shaderConfig)),
    skipDuplicateFrames(skipDuplicateFrames),
    hardware(renderingOptions.hardwareAccelerated),
    pixelFormat(renderingOptions.pixelFormat),
    immersiveModeEnabled(immersiveModeEnabled),
    immersiveMode(immersiveModeConfig),
    videoLayout(bottomLeftOrigin, rotation, viewportRect, viewportAlignment) {
    // First of all (see GlGraphics::setCoreScreen).
    if (hardware) {
        graphics.setCoreScreen(renderingOptions.width, renderingOptions.height, renderingOptions.useDepth, renderingOptions.useStencil);
    }
    updateProgram();
}

/** The shaders of a filter, one per pass; empty when the device can't build one of them. */
static std::vector<std::unique_ptr<Shader>> buildShaders(Graphics& graphics, const ShaderManager::Chain& chain) {
    std::vector<std::unique_ptr<Shader>> result;
    for (const auto& pass : chain.passes) {
        auto shader = graphics.createShader(pass.source);
        if (!shader) return {};
        result.push_back(std::move(shader));
    }
    return result;
}

void Video::updateProgram() {
    if (loadedShaderType.has_value() && loadedShaderType.value() == requestedShaderConfig) {
        return;
    }

    auto newChain = ShaderManager::getShader(requestedShaderConfig);
    auto newShaders = buildShaders(graphics, newChain);
    if (newShaders.empty()) {
        // NeoBandit: a filter this device's driver refuses shows the plain picture, not an error.
        LOGE("Could not build the video filter, using the default one.");
        newChain = ShaderManager::getShader(ShaderManager::Config { ShaderManager::Type::SHADER_DEFAULT, { } });
        newShaders = buildShaders(graphics, newChain);
        if (newShaders.empty()) throw std::runtime_error("Cannot create gl program");
    }

    chain = std::move(newChain);
    shaders = std::move(newShaders);
    loadedShaderType = requestedShaderConfig;
    consoleSizes.clear();
    if (const auto sizes = requestedShaderConfig.params.find("CONSOLE_SIZES"); sizes != requestedShaderConfig.params.end()) {
        std::istringstream text(sizes->second);
        float width, height;
        char separator;
        while (text >> width >> separator >> height) {
            if (width > 0 && height > 0) consoleSizes.emplace_back(width, height);
            text >> separator;
        }
    }
    updatePasses();
}

/** For the game's picture as it is now: at once, there may be no new one for a while. */
void Video::updatePasses() {
    passes.clear();
    if (game == nullptr) return;
    game->setLinear(chain.linearTexture);
    for (size_t i = 0; i + 1 < chain.passes.size(); i++) {
        const auto& pass = chain.passes[i];
        const auto scaled = [&](unsigned size) { return std::clamp(unsigned(std::lround(float(size) * pass.scale)), 1u, graphics.largestPicture()); };
        passes.push_back(graphics.createTarget(scaled(game->width), scaled(game->height), pass.linear, false));
    }
}

void Video::renderFrame(bool force) {
    // [force]: draw the last picture again even if it didn't change (fast-forward steps without a new
    // picture). Drawing nothing would show the screen's other buffer, an older picture (ghosting).
    if (!force && skipDuplicateFrames && !isDirty) return;
    // The core may be the one calling: a filter that can't be made would end the app.
    if (graphics.isBroken()) return;
    isDirty = false;

    graphics.clearScreen();
    updateProgram();
    if (game == nullptr) return;

    const Graphics::Area screen {0, 0, videoLayout.getScreenWidth(), videoLayout.getScreenHeight()};
    if (immersiveModeEnabled) {
        immersiveMode.renderBackground(
            graphics,
            screen,
            videoLayout.getBackgroundVertices(),
            videoLayout.getRelativeForegroundBounds(),
            videoLayout.getFramebufferVertices(),
            *game
        );
    }

    Graphics::Draw draw;
    draw.coordinates = videoLayout.getTextureCoordinates().data();
    draw.picture = game;
    draw.area = screen;
    const float consoleScale = getConsoleScale();
    draw.values.textureSize[0] = float(frameWidth);
    draw.values.textureSize[1] = float(frameHeight);
    draw.values.consoleSize[0] = float(frameWidth) / consoleScale;
    draw.values.consoleSize[1] = float(frameHeight) / consoleScale;
    draw.values.screenDensity = getScreenDensity();
    // Its corners: 0, 0; then 0, 1; then 1, 0. It may be on its side.
    const auto& corners = videoLayout.getForegroundVertices();
    const auto length = [&](size_t corner) {
        return std::hypot((corners[corner] - corners[0]) * float(screen.width) / 2, (corners[corner + 1] - corners[1]) * float(screen.height) / 2);
    };
    draw.values.shownSize[0] = length(4);
    draw.values.shownSize[1] = length(2);
    for (size_t i = 0; i < shaders.size(); i++) {
        const bool last = i + 1 == shaders.size();
        draw.shader = shaders[i].get();
        draw.previous = i > 0 ? passes[i - 1].get() : nullptr;
        draw.target = last ? nullptr : passes[i].get();
        draw.vertices = last ? videoLayout.getForegroundVertices().data() : videoLayout.getFramebufferVertices().data();
        graphics.draw(draw);
    }
}

float Video::getScreenDensity() const {
    return std::min(float(videoLayout.getScreenWidth()) / float(frameWidth), float(videoLayout.getScreenHeight()) / float(frameHeight));
}

float Video::getConsoleScale() const {
    const float width = float(frameWidth), height = float(frameHeight);
    if (consoleSizes.empty() || width <= 0 || height <= 0) return 1;
    // Consoles with two screens have several layouts: the one with this picture's shape.
    auto difference = [&](const std::pair<float, float>& size) {
        return std::abs(std::log((width / height) / (size.first / size.second)));
    };
    const auto closest = std::min_element(consoleSizes.begin(), consoleSizes.end(), [&](const auto& a, const auto& b) {
        return difference(a) < difference(b);
    });
    return std::max(1.0F, std::round(height / closest->second));
}

void Video::onNewFrame(const void *data, unsigned width, unsigned height, size_t pitch) {
    if (data == nullptr) return;
    const Picture* before = game;
    const unsigned oldWidth = before != nullptr ? before->width : 0, oldHeight = before != nullptr ? before->height : 0;
    if (hardware) {
        game = graphics.corePicture(width, height);
    } else {
        uploadFrame(data, width, height, pitch);
    }
    if (game == nullptr) return;
    frameWidth = width;
    frameHeight = height;
    isDirty = true;
    if (game != before || game->width != oldWidth || game->height != oldHeight) updatePasses();
}

void Video::uploadFrame(const void* data, unsigned width, unsigned height, size_t pitch) {
    if (width == 0 || height == 0) return;
    if (!uploaded || uploaded->width != width || uploaded->height != height) {
        // The old one first: there may not be much memory.
        game = nullptr;
        uploaded.reset();
        uploaded = graphics.createPicture(
            width, height, pixelFormat == RETRO_PIXEL_FORMAT_XRGB8888 ? PixelFormat::XRGB8888 : PixelFormat::RGB565, chain.linearTexture
        );
    }
    if (pixelFormat == RETRO_PIXEL_FORMAT_0RGB1555) {
        // Into our own memory: the frame is the core's, which may draw only part of the next one over it.
        const auto* pixels = static_cast<const uint16_t*>(data);
        convertedFrame.resize(frameBytes(width, height, pitch, 2) / 2);
        for (size_t i = 0; i < convertedFrame.size(); i++) {
            const unsigned pixel = pixels[i];
            convertedFrame[i] = uint16_t((pixel & 0x1F) | (pixel & 0x3E0) << 1 | (pixel & 0x7C00) << 1);
        }
        data = convertedFrame.data();
    }
    uploaded->upload(data, pitch);
    game = uploaded.get();
}

void Video::updateScreenSize(unsigned width, unsigned height) {
    videoLayout.updateScreenSize(width, height);
    graphics.setScreenSize(width, height);
}

void Video::updateViewportSize(Rect viewportRect) {
    videoLayout.updateViewportSize(viewportRect);
}

void Video::updateViewportAlignment(unsigned int viewportAlignment) {
    videoLayout.updateViewportAlignment(viewportAlignment);
}

void Video::updateRendererSize(unsigned int width, unsigned int height) {
    LOGD("Updating renderer size: %d x %d", width, height);
    if (hardware) graphics.setCoreScreen(width, height, false, false);
}

void Video::updateRotation(float rotation) {
    videoLayout.updateRotation(rotation);
}

void Video::updateShaderType(ShaderManager::Config shaderConfig) {
    requestedShaderConfig = std::move(shaderConfig);
    // NeoBandit: shown right away, also when the game repeats its picture.
    isDirty = true;
}

void Video::updateAspectRatio(float aspectRatio) {
    videoLayout.updateAspectRatio(aspectRatio);
}

} //namespace libretrodroid
