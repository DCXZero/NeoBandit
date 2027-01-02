// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "graphics/graphics.h"

struct ImDrawList;
struct ImFont;
struct ImGuiContext;
struct ImVec2;

namespace bigscreen {

/** Red in the lowest byte, then green, blue and opacity. */
using Color = uint32_t;
/** From 0xRRGGBB. */
constexpr Color solid(uint32_t rgb) { return 0xff000000 | (rgb & 0xff) << 16 | (rgb & 0xff00) | (rgb >> 16 & 0xff); }
constexpr Color faded(Color color, float opacity) { return (color & 0xffffff) | uint32_t(float(color >> 24) * opacity + 0.5f) << 24; }
constexpr Color WHITE = 0xffffffff, BLACK = 0xff000000;

struct Box {
    float x = 0, y = 0, w = 0, h = 0;
    float right() const { return x + w; }
    float bottom() const { return y + h; }
    bool has(float px, float py) const { return px >= x && px < right() && py >= y && py < bottom(); }
    Box grown(float by) const { return {x - by, y - by, w + 2 * by, h + 2 * by}; }
    Box moved(float dx, float dy) const { return {x + dx, y + dy, w, h}; }
};

struct Point {
    float x = 0, y = 0;
};

/** Rows of red, green, blue and opacity, which the others are multiplied by already. */
struct Pixels {
    unsigned width = 0, height = 0;
    std::vector<uint8_t> bytes;
};

/** Fonts' files. They must outlive the canvas. */
struct Fonts {
    std::string_view medium, bold;
    /** Goes with both. */
    std::string_view symbols;
};

/**
 * What the full-screen UI draws on. Its units are those of a screen 720 lines high or more, and 1280 across or
 * more, whatever the real one has; in small windows, fewer. Shapes and letters are Dear ImGui's, drawn with our own graphics.
 */
class Canvas {
public:
    explicit Canvas(const Fonts& fonts);
    ~Canvas();
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    /** For the letters that the fonts lack: Japanese, Arabic... The first ones have priority. */
    void addLetters(std::vector<uint8_t> font);

    /** For languages from right to left: everything is where a mirror would show it, except for what pictures and texts have in them. */
    void setMirrored(bool on) { mirrored = on; }
    bool isMirrored() const { return mirrored; }

    /** In pixels. [least]: pixels of a unit, for the letters to be readable, unless too little would fit. */
    void begin(unsigned width, unsigned height, float least = 0);
    void end(libretrodroid::Graphics& graphics);
    /** Before the graphics are gone. */
    void forget();

    float width() const { return w; }
    float height() const { return h; }
    /** Pixels of a unit. */
    float scale() const { return pixels; }

    void fill(const Box& box, Color color, float round = 0);
    void outline(const Box& box, Color color, float round, float thick);
    /** Both of the same color, one more solid. */
    void across(const Box& box, Color left, float rightOpacity, float round);
    /** From its top left corner to the other one; as solid as [first] everywhere. */
    void blend(const Box& box, Color first, Color last, float round);
    /** The whole screen, from [color] to [most] by what [much] says of each place (0 to 1 across and down). As solid as [color] everywhere. */
    void background(Color color, Color most, float (*much)(float x, float y));
    void circle(float x, float y, float radius, Color color);
    /** With round ends, from [first] at the left of [colors] to [last] at its right, as the screen shows them: never mirrored. */
    void pill(const Box& box, const Box& colors, Color first, Color last);
    /** With round ends, less and less white from its top to its bottom. */
    void shine(const Box& box, float top, float bottom);
    /** Of any form. [points]: from the corner of [place], and [size] times bigger. Never mirrored, as what pictures have in them. */
    void shape(const Box& place, float size, const std::vector<Point>& points, Color color);
    /** Along them, and back to the first one if it's [closed]. [thick]: also in their size. */
    void line(const Box& place, float size, const std::vector<Point>& points, Color color, float thick, bool closed);
    void picture(const libretrodroid::Picture& picture, const Box& box, Color tint = WHITE, float round = 0);
    /** Where what's drawn next starts, for moveSince(). */
    int mark() const;
    /** Everything drawn after [mark], moved and as solid as [opacity] says. It stays inside the clip there is now. */
    void moveSince(int mark, float dx, float dy, float opacity);
    /** Everything drawn after [mark], turned around a point, in degrees. */
    void turnSince(int mark, float x, float y, float degrees);
    void clip(const Box& box);
    void unclip();

    struct Text {
        float size = 16;
        Color color = WHITE;
        bool bold = false;
        /** Of the text, where [x] is; before mirroring. */
        enum class Side { Left, Center, Right } side = Side::Left;
        /** Longer than this ends in dots. */
        float most = 1e6f;
    };
    /** [middle]: of the line. Returns how wide it is. */
    float text(float x, float middle, std::string_view text, const Text& how);
    float widthOf(std::string_view text, float size, bool bold = false) const;
    /** In as many lines as it needs, each in the middle if [centered]. Returns how high they are. */
    float paragraph(float x, float top, float wide, std::string_view text, float size, Color color, bool bold = false, bool centered = false);
    float heightOf(std::string_view text, float wide, float size, bool bold = false) const;
    int linesOf(std::string_view text, float wide, float size, bool bold = false) const;
    /** In [most] lines at most, the last one ending in dots if there's more. Returns how many there are. */
    int fewLines(float x, float top, float wide, std::string_view text, float size, Color color, bool bold, int most);
    /** Of a joined() text. */
    float measure(std::string_view text, float size, bool bold) const;

private:
    ImFont* font(bool bold) const { return bold ? boldFont : mediumFont; }
    void updateTextures(libretrodroid::Graphics& graphics);
    /** On the screen. */
    float placeOf(float x, float wide) const { return mirrored ? w - x - wide : x; }
    std::vector<ImVec2> onScreen(const Box& place, float size, const std::vector<Point>& points) const;
    Box placeOf(const Box& box) const { return {placeOf(box.x, box.w), box.y, box.w, box.h}; }
    /** With round ends. Returns where its vertices start. */
    int addPill(const Box& box, Color color);
    void write(float x, float top, std::string_view line, float size, Color color, bool bold);

    ImGuiContext* context;
    ImFont *mediumFont, *boldFont;
    std::list<std::vector<uint8_t>> moreLetters;
    bool mirrored = false;
    ImDrawList* list = nullptr;
    /** The letters', by ImGui's number for each. */
    std::map<int, std::unique_ptr<libretrodroid::Picture>> textures;
    float w = 1280, h = 720, pixels = 1;
};

} // namespace bigscreen
