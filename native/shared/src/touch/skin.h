// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: how the touch controls look: turns a layout and what's pressed into a list of simple
// shapes, back to front. Each platform only has to draw those (no graphics API here).

#ifndef LEMUROID_SHARED_TOUCH_SKIN_H
#define LEMUROID_SHARED_TOUCH_SKIN_H

#include <cstdint>
#include <string>
#include <vector>

#include "engine.h"
#include "layout.h"

namespace lemuroid::touch {

struct Color {
    /** 0..1, not premultiplied. */
    float red = 0, green = 0, blue = 0, alpha = 0;

    static constexpr Color grey(float level, float alpha) { return {level, level, level, alpha}; }
    /** 0xAARRGGBB. */
    uint32_t argb(float opacity = 1) const;
};

/** One kind of surface, at rest and pressed, with a soft shadow [shadowWidth] dp wide. */
struct Surface {
    Color fill, pressedFill;
    Color shadow;
    float shadowWidth = 0;
};

/**
 * A skin changes looks only: every skin has the same positions, sizes and touch areas. The app
 * draws the labels and icons, so skins never contain text, and it makes the pressed look itself.
 */
struct Skin {
    std::string id;
    /** Behind all the controls, where they aren't over the game. */
    Surface panel;
    /** Behind each control: a dial, a button's rim, a stick's ring. */
    Surface base;
    Surface button;
    /** The spots that press two buttons. */
    Surface composite;
    Color icon, pressedIcon;
    /** Around buttons with turbo on and switches that are on. */
    Color halo;
    float haloWidth = 0;
    /** Between a control's edge and the button on it, in dp. */
    float buttonInset = 0;
    /** In control sizes: a stick's ring and its cap, and how far the cap moves. */
    float stickRing = 1, stickCap = 1, stickTravel = 0;
};

/** Lemuroid's own look: light see-through circles on darker ones. */
const Skin& lemuroidClassic();

struct Shape {
    enum class Kind {
        /** A filled rectangle with round corners (radius: half the size for a circle). */
        Fill = 0,
        /** The same, blurred over [blur] pixels outwards. */
        Shadow = 1,
        /** A thick line with round ends, from left,top to right,bottom; [radius]: half its thickness. */
        Capsule = 2,
        /** Light around a circle: strongest at [radius], gone [blur] pixels further out. */
        Halo = 3,
        /** [asset]: an Icon. */
        Icon = 4,
        /** Bold text in the middle; [asset]: its place in Layout's labels (see [labels]); [radius]: its size. */
        Label = 5,
    };
    Kind kind = Kind::Fill;
    Rect rect;
    float radius = 0, blur = 0;
    uint32_t color = 0;
    int asset = 0;
};

/** What the app switches on by itself. */
struct Highlights {
    /** Buttons with turbo on. */
    uint32_t turbo = 0;
    /** Switches that are on (fast-forward, the keypad): they look held down. */
    uint32_t active = 0;
};

/** Every label in [layout], in the order Shape::asset counts them. */
std::vector<std::string> labels(const Layout& layout);

/** What to draw, into [shapes] (cleared first). [opacity]: 1 is the skin's own. */
void draw(const Engine& engine, const Skin& skin, float density, float opacity, const Highlights& highlights,
          std::vector<Shape>& shapes);

} // namespace lemuroid::touch

#endif //LEMUROID_SHARED_TOUCH_SKIN_H
