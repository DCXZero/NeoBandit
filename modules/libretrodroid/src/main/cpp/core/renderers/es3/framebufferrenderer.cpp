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

#include "framebufferrenderer.h"

#include <algorithm>

#include "es3utils.h"
#include "../../log.h"

namespace libretrodroid {

FramebufferRenderer::FramebufferRenderer(
    unsigned width,
    unsigned height,
    bool depth,
    bool stencil,
    ShaderManager::Chain shaders
) {
    this->depth = depth;
    this->stencil = stencil;
    this->width = std::max(width, 1u);
    this->height = std::max(height, 1u);
    this->shaders = std::move(shaders);

    // First of all, so it gets the same id again after a lost graphics context (see initializeBuffers).
    glGenFramebuffers(1, &framebuffer->framebuffer);
    initializeBuffers();
}

void FramebufferRenderer::onNewFrame(const void *data, unsigned width, unsigned height, size_t pitch) {
    Renderer::onNewFrame(data, width, height, pitch);

    // Lemuroid-S: some cores draw a bigger picture than the size they announce (vecx: the announced
    // one is its software picture's): without this it's cut off, from the next frame on it isn't.
    if (width > this->width || height > this->height) updateRenderedResolution(width, height);

    if (isDirty) {
        initializeBuffers();
        isDirty = false;
    }
}

void FramebufferRenderer::initializeBuffers() {
    // Lemuroid-S: the framebuffer the core draws into keeps its id for good. Some cores (mupen64plus)
    // ask for it once, when they start: with a new id they kept drawing into the old one and the
    // screen stayed black.
    ES3Utils::allocateFramebuffer(*framebuffer, width, height, shaders.linearTexture, false, depth, stencil);
    buildPasses();
}

void FramebufferRenderer::buildPasses() {
    // The old ones are freed, or every change of resolution or filter kept their memory.
    if (framebuffers) {
        for (auto& pass : *framebuffers) ES3Utils::deleteFramebuffer(std::move(pass));
    }
    framebuffers = ES3Utils::buildShaderPasses(framebuffer->width, framebuffer->height, shaders);
}

uintptr_t FramebufferRenderer::getTexture() {
    return framebuffer->texture;
}

uintptr_t FramebufferRenderer::getFramebuffer() {
    return framebuffer->framebuffer;
}

void FramebufferRenderer::setPixelFormat(int pixelFormat) {
    // TODO... Here we should handle 32bit framebuffers.
}

void FramebufferRenderer::updateRenderedResolution(unsigned int width, unsigned int height) {
    // A picture without a size can't have a framebuffer: the last one stays.
    if (width == 0 || height == 0) return;
    if (this->width != width || this->height != height) {
        this->width = width;
        this->height = height;
        isDirty = true;
    }
}

bool FramebufferRenderer::rendersInVideoCallback() {
    return true;
}

void FramebufferRenderer::setShaders(ShaderManager::Chain shaders) {
    if (shaders != this->shaders) {
        // Lemuroid-S: only the filter's own passes change; the game's picture stays, so it's shown
        // with the new filter right away.
        this->shaders = std::move(shaders);
        ES3Utils::setLinear(*framebuffer, this->shaders.linearTexture);
        buildPasses();
    }
}

Renderer::PassData FramebufferRenderer::getPassData(unsigned int layer) {
    PassData result;

    if (layer >= 0 && layer < framebuffers->size()) {
        result.framebuffer = framebuffers->at(layer)->framebuffer;
        result.width = framebuffers->at(layer)->width;
        result.height = framebuffers->at(layer)->height;
    }

    if (layer > 0 && layer < framebuffers->size() + 1) {
        result.texture = framebuffers->at(layer - 1)->texture;
    }

    return result;
}

} //namespace libretrodroid
