// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QImage>

#include <string>

namespace app {

/**
 * Draws short messages (or HTML, for colours and tables) over the game's picture. Leaves the OpenGL state as it was, for the core.
 */
class Overlay {
public:
    /** [lines]: how many of its lines of text fit in the window's height. */
    explicit Overlay(int lines = 32) : lines(lines) {}

    enum class Place { Bottom, Center, TopLeft, TopRight, Everywhere };
    /** Darkens the whole picture: from 0 to 1. */
    void darken(float amount, int width, int height) { draw(std::to_string(amount), Place::Everywhere, width, height); }

    void draw(const std::string& text, Place place, int width, int height);
    /** The OpenGL context is gone, or going. */
    void forget() { texture = program = vertices = corners = 0; shown.clear(); }

private:
    void prepare();
    static QImage drawn(const std::string& text, int fontSize);
    void upload(const QImage& picture, const std::string& text, int fontSize);

    const int lines;
    std::string shown;
    int textWidth = 0, textHeight = 0, shownSize = 0;
    unsigned texture = 0, program = 0, vertices = 0, corners = 0;
};

} // namespace app
