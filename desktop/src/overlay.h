// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <string>

namespace app {

/**
 * Draws short messages (or HTML, for colours and tables) over the game's picture. Leaves the OpenGL state as it was, for the core.
 */
class Overlay {
public:
    enum class Place { Bottom, Center, TopLeft, TopRight };

    void draw(const std::string& text, Place place, int width, int height);
    /** The OpenGL context is gone, or going. */
    void forget() { texture = framebuffer = 0; shown.clear(); }

private:
    bool upload(const std::string& text, int fontSize);

    std::string shown;
    int textWidth = 0, textHeight = 0, shownSize = 0;
    unsigned texture = 0, framebuffer = 0;
};

} // namespace app
