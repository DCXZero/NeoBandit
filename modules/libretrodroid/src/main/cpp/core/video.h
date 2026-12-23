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

#ifndef LIBRETRODROID_VIDEO_H
#define LIBRETRODROID_VIDEO_H

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "graphics/graphics.h"
#include "immersivemode.h"
#include "shadermanager.h"
#include "utils/rect.h"
#include "videolayout.h"

namespace libretrodroid {

class Video {
public:

    struct RenderingOptions {
        bool hardwareAccelerated = false;
        unsigned int width;
        unsigned int height;
        bool useDepth;
        bool useStencil;
        int pixelFormat;
    };

    /** Draws with [graphics], which outlives it. */
    Video(
        Graphics& graphics,
        RenderingOptions renderingOptions,
        ShaderManager::Config shaderConfig,
        bool bottomLeftOrigin,
        float rotation,
        bool skipDuplicateFrames,
        bool immersiveMode,
        Rect viewportRect,
        ImmersiveMode::Config immersiveModeConfig,
        unsigned int viewportAlignment
    );

    VideoLayout& getLayout() { return videoLayout; }

    void updateAspectRatio(float aspectRatio);
    void updateScreenSize(unsigned screenWidth, unsigned screenHeight);
    void updateViewportSize(Rect viewportRect);
    void updateViewportAlignment(unsigned int viewportAlignment);
    void updateRendererSize(unsigned width, unsigned height);
    void updateRotation(float rotation);
    void setImmersiveMode(bool enabled) { immersiveModeEnabled = enabled; }

    void updateShaderType(ShaderManager::Config shaderConfig);

    void renderFrame(bool force = false);

    void onNewFrame(const void *data, unsigned width, unsigned height, size_t pitch);

    /** The core draws the picture on the graphics card: it's shown as soon as it says so. */
    bool rendersInVideoCallback() const { return hardware; }

private:
    void updateProgram();
    void updatePasses();
    /** What onNewFrame() gets from cores that draw with the processor. */
    void uploadFrame(const void* data, unsigned width, unsigned height, size_t pitch);

    float getScreenDensity() const;
    /** How many times bigger than the console's own the core's picture is, for the scanlines and the
     *  LCD grid: high internal resolutions don't make them too thin to see. */
    float getConsoleScale() const;

private:
    Graphics& graphics;

    ShaderManager::Config requestedShaderConfig = ShaderManager::Config {
        ShaderManager::Type::SHADER_DEFAULT, { }
    };
    /** The filter's parameter "CONSOLE_SIZES": the picture's sizes on the console ("256x384,512x192"). */
    std::vector<std::pair<float, float>> consoleSizes;
    std::optional<ShaderManager::Config> loadedShaderType = std::nullopt;

    bool isDirty = false;
    bool skipDuplicateFrames = false;

    /** The filter, one shader per pass, and the pictures its passes but the last draw on. */
    ShaderManager::Chain chain;
    std::vector<std::unique_ptr<Shader>> shaders;
    std::vector<std::unique_ptr<Picture>> passes;

    const bool hardware;
    const int pixelFormat;
    /** The game's: ours, or the core's. Null before the first one. */
    Picture* game = nullptr;
    std::unique_ptr<Picture> uploaded;
    std::vector<uint16_t> convertedFrame;
    /** As the core said: its own picture may be bigger. */
    unsigned frameWidth = 0, frameHeight = 0;

    bool immersiveModeEnabled = false;
    ImmersiveMode immersiveMode;
    VideoLayout videoLayout;
};

}

#endif //LIBRETRODROID_VIDEO_H
