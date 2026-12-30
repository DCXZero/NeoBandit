// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QImage>

#include <memory>
#include <string>

#include "graphics/graphics.h"
#include "notice.h"

namespace app {

/**
 * Draws notices, or HTML for colours and tables, over the game's picture.
 */
class Overlay {
public:
    using Graphics = libretrodroid::Graphics;

    /** [lines]: how many of its lines of text fit in the window's height. */
    explicit Overlay(int lines = 45) : lines(lines) {}

    enum class Place { BottomLeft, Bottom, Center, TopLeft, TopRight, Everywhere };
    /** Darkens the whole picture: from 0 to 1. */
    void darken(Graphics& graphics, float amount, int width, int height) {
        draw(graphics, {.icon = {}, .text = std::to_string(amount)}, Place::Everywhere, width, height);
    }

    /** [opacity]: from 0 to 1. [past]: how far from the edge, for one that comes after others. [left]: how far from the left edge, for BottomLeft. Returns where the next one goes. */
    int draw(Graphics& graphics, const Notice& notice, Place place, int width, int height, float opacity = 1, int past = 0, int left = 0);
    /** Before the graphics it was drawn with are gone. */
    void forget() { picture.reset(); }

private:
    static QImage drawn(const Notice& notice, int fontSize);

    const int lines;
    Notice shown;
    int shownSize = 0;
    std::unique_ptr<libretrodroid::Picture> picture;
};

} // namespace app
