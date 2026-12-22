// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "overlay.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <vector>

#include "gl.h"

namespace app {

namespace {

constexpr int LETTER = SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE, LINE = LETTER + 4, MARGIN = 6;

std::vector<std::string> linesOf(const std::string& text) {
    std::vector<std::string> lines(1);
    for (const char c : text) {
        if (c == '\n') lines.emplace_back();
        else lines.back() += c;
    }
    return lines;
}

} // namespace

bool Overlay::upload(const std::string& text) {
    const auto lines = linesOf(text);
    size_t longest = 0;
    for (const auto& line : lines) longest = std::max(longest, SDL_utf8strlen(line.c_str()));
    textWidth = int(longest) * LETTER + 2 * MARGIN;
    textHeight = int(lines.size()) * LINE - (LINE - LETTER) + 2 * MARGIN;
    SDL_Surface* surface = SDL_CreateSurface(textWidth, textHeight, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer* renderer = surface != nullptr ? SDL_CreateSoftwareRenderer(surface) : nullptr;
    if (renderer != nullptr) {
        SDL_SetRenderDrawColor(renderer, 24, 24, 28, 255);
        SDL_RenderClear(renderer);
        SDL_SetRenderDrawColor(renderer, 240, 240, 240, 255);
        float y = MARGIN;
        for (const auto& line : lines) {
            SDL_RenderDebugText(renderer, MARGIN, y, line.c_str());
            y += LINE;
        }
        SDL_RenderPresent(renderer);
        if (texture == 0) {
            glGenTextures(1, &texture);
            glGenFramebuffers(1, &framebuffer);
        }
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, surface->pitch / 4);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, textWidth, textHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, surface->pixels);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
        glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
        shown = text;
        SDL_DestroyRenderer(renderer);
    }
    const bool ok = renderer != nullptr;
    SDL_DestroySurface(surface);
    return ok;
}

void Overlay::draw(const std::string& text, Place place, int width, int height) {
    if (text.empty() || width <= 0 || height <= 0) return;
    GLint unit = 0, bound = 0, alignment = 0, rowLength = 0, unpack = 0, reads = 0, draws = 0;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
    glGetIntegerv(GL_UNPACK_ROW_LENGTH, &rowLength);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &unpack);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &reads);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draws);
    const bool scissor = glIsEnabled(GL_SCISSOR_TEST);

    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    if (text == shown || upload(text)) {
        // Whole multiples of the letters' pixels, about as tall as the interface's text at this size.
        int scale = std::max(1, height / 360);
        while (scale > 1 && textWidth * scale > width) scale--;
        const int w = textWidth * scale, h = textHeight * scale;
        const int x = place == Place::Center ? (width - w) / 2 : 8 * scale;
        const int y = place == Place::Center ? (height - h) / 2 : 8 * scale;
        glBindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        // The text's first row is its top; the window's is its bottom.
        glBlitFramebuffer(0, 0, textWidth, textHeight, x, y + h, x + w, y, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }

    if (scissor) glEnable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(reads));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(draws));
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, GLuint(unpack));
    glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, rowLength);
    glBindTexture(GL_TEXTURE_2D, GLuint(bound));
    glActiveTexture(GLenum(unit));
}

void clearWindow(int width, int height) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glClearColor(24 / 255.0f, 24 / 255.0f, 28 / 255.0f, 1);
    glClear(GL_COLOR_BUFFER_BIT);
}

} // namespace app
