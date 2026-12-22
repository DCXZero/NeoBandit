// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <string>

namespace app {

/**
 * Draws plain text over the picture (or on an empty window) with SDL's built-in letters. A stand-in
 * for the real interface. Leaves the OpenGL state as it was, for the core.
 */
class Overlay {
public:
    enum class Place { Bottom, Center };

    void draw(const std::string& text, Place place, int width, int height);
    /** The OpenGL context is gone, or going. */
    void forget() { texture = framebuffer = 0; shown.clear(); }

private:
    bool upload(const std::string& text);

    std::string shown;
    int textWidth = 0, textHeight = 0;
    unsigned texture = 0, framebuffer = 0;
};

void clearWindow(int width, int height);

} // namespace app
