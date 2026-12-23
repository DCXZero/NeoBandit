// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QImage>

#include <string>

namespace app {

/** A short message over the game, with one of resources/icons (or none). */
struct Notice {
    std::string icon;
    std::string text;
    /** Something went wrong: the icon is red. */
    bool problem = false;

    bool operator==(const Notice&) const = default;
};

/**
 * Draws notices, or HTML for colours and tables, over the game's picture. Leaves the OpenGL state as it was, for the core.
 */
class Overlay {
public:
    /** [lines]: how many of its lines of text fit in the window's height. */
    explicit Overlay(int lines = 45) : lines(lines) {}

    enum class Place { BottomLeft, Center, TopLeft, TopRight, Everywhere };
    /** Darkens the whole picture: from 0 to 1. */
    void darken(float amount, int width, int height) { draw({.icon = {}, .text = std::to_string(amount)}, Place::Everywhere, width, height); }

    /** [opacity]: from 0 to 1. [past]: how far from the edge, for one that comes after others. Returns where the next one goes. */
    int draw(const Notice& notice, Place place, int width, int height, float opacity = 1, int past = 0);
    /** The OpenGL context is gone, or going. */
    void forget() { texture = program = vertices = corners = 0; shown = {}; }

private:
    void prepare();
    static QImage drawn(const Notice& notice, int fontSize);
    void upload(const QImage& picture, const Notice& notice, int fontSize);

    const int lines;
    Notice shown;
    int textWidth = 0, textHeight = 0, shownSize = 0;
    unsigned texture = 0, program = 0, vertices = 0, corners = 0;
    int opacityPlace = -1;
};

} // namespace app
