// SPDX-License-Identifier: GPL-3.0-or-later

#include "skin.h"

#include <algorithm>
#include <cmath>

namespace lemuroid::touch {

namespace {

/** An icon's size, and the tallest a label gets, in button sizes. */
constexpr float CONTENT_SIZE = 0.5f;

Rect scaled(const Rect& r, float by) {
    const float half = r.width() / 2 * by;
    return {r.centerX() - half, r.centerY() - half, r.centerX() + half, r.centerY() + half};
}

Rect inset(const Rect& r, float by) { return {r.left + by, r.top + by, r.right - by, r.bottom - by}; }

/** A stick's square range back as the round one it moves in. */
Point squareToCircle(Point p) {
    return {p.x * std::sqrt(1 - p.y * p.y / 2), p.y * std::sqrt(1 - p.x * p.x / 2)};
}

/** Characters, not bytes. */
size_t length(const std::string& text) {
    return static_cast<size_t>(std::count_if(text.begin(), text.end(), [](char c) { return (c & 0xC0) != 0x80; }));
}

class Painter {
public:
    Painter(const Skin& skin, float density, float opacity, std::vector<Shape>& shapes)
        : skin_(skin), density_(density), opacity_(opacity), shapes_(shapes) {}

    void surface(const Rect& rect, const Surface& surface, bool pressed, float radius) {
        if (surface.shadow.alpha > 0 && surface.shadowWidth > 0) {
            add({.kind = Shape::Kind::Shadow, .rect = rect, .radius = radius, .blur = surface.shadowWidth * density_,
                 .color = surface.shadow.argb(opacity_)});
        }
        add({.kind = Shape::Kind::Fill, .rect = rect, .radius = radius,
             .color = (pressed ? surface.pressedFill : surface.fill).argb(opacity_)});
    }

    void circle(const Rect& rect, const Surface& s, bool pressed) { surface(rect, s, pressed, rect.width() / 2); }

    void capsule(const Rect& from, const Rect& to) {
        Shape shape{.kind = Shape::Kind::Capsule,
                    .rect = {from.centerX(), from.centerY(), to.centerX(), to.centerY()},
                    .radius = from.width() / 2 + skin_.base.shadowWidth * density_,
                    .color = skin_.base.shadow.argb(opacity_)};
        add(shape);
        shape.radius = from.width() / 2;
        shape.color = skin_.base.fill.argb(opacity_);
        add(shape);
    }

    /** A button on its place [rect], with its icon or label. */
    void button(const Rect& rect, const Spot* spot, int label, bool pressed, bool halo) {
        const Rect face = inset(rect, skin_.buttonInset * density_);
        if (halo) {
            const float width = skin_.haloWidth * density_;
            add({.kind = Shape::Kind::Halo, .rect = inset(face, -width), .radius = face.width() / 2, .blur = width,
                 .color = skin_.halo.argb(opacity_)});
        }
        circle(face, skin_.button, pressed);
        if (spot == nullptr) return;
        const uint32_t color = (pressed ? skin_.pressedIcon : skin_.icon).argb(opacity_);
        if (spot->icon != Icon::None) {
            add({.kind = Shape::Kind::Icon, .rect = scaled(face, CONTENT_SIZE), .color = color,
                 .asset = static_cast<int>(spot->icon)});
        } else if (label >= 0) {
            const float size = std::min(face.height() * CONTENT_SIZE,
                                        face.width() / static_cast<float>(length(spot->label)));
            add({.kind = Shape::Kind::Label, .rect = face, .radius = size, .color = color, .asset = label});
        }
    }

private:
    void add(Shape shape) { shapes_.push_back(shape); }

    const Skin& skin_;
    float density_, opacity_;
    std::vector<Shape>& shapes_;
};

} // namespace

uint32_t Color::argb(float opacity) const {
    auto byte = [](float value) { return static_cast<uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255)); };
    return byte(alpha * opacity) << 24 | byte(red) << 16 | byte(green) << 8 | byte(blue);
}

const Skin& lemuroidClassic() {
    static const Skin skin{
            .id = "classic",
            .panel = {.fill = Color::grey(0, 0.35f), .pressedFill = {}, .shadow = Color::grey(0, 0.10f), .shadowWidth = 2},
            // Dark, so the light buttons stand out over bright and dark games alike.
            .base = {.fill = Color::grey(0.08f, 0.45f), .pressedFill = Color::grey(0.08f, 0.45f),
                     .shadow = Color::grey(0, 0.10f), .shadowWidth = 4},
            .button = {.fill = Color::grey(1, 0.5f), .pressedFill = Color::grey(0, 0.5f),
                       .shadow = Color::grey(0, 0.05f), .shadowWidth = 4},
            .composite = {.fill = Color::grey(1, 0.125f), .pressedFill = Color::grey(0, 0.125f),
                          .shadow = Color::grey(0, 0.05f), .shadowWidth = 4},
            .icon = Color::grey(0, 0.5f),
            .pressedIcon = Color::grey(1, 0.5f),
            .halo = {.red = 127 / 255.0f, .green = 219 / 255.0f, .blue = 1, .alpha = 0.9f},
            .haloWidth = 10,
            .buttonInset = 8,
            .stickRing = 0.8f,
            .stickCap = 0.66f,
            .stickTravel = 0.25f,
    };
    return skin;
}

std::vector<std::string> labels(const Layout& layout) {
    std::vector<std::string> result;
    for (const auto& control : layout.controls) {
        for (const auto& spot : control.spots) {
            if (!spot.label.empty()) result.push_back(spot.label);
        }
    }
    return result;
}

void draw(const Engine& engine, const Skin& skin, float density, float opacity, const Highlights& highlights,
          std::vector<Shape>& shapes) {
    shapes.clear();
    const auto& layout = engine.layout();
    Painter paint(skin, density, opacity, shapes);
    for (const auto& panel : layout.panels) paint.surface(panel, skin.panel, false, 0);

    int label = 0;
    for (size_t i = 0; i < layout.controls.size(); i++) {
        const auto& control = layout.controls[i];
        const auto& look = engine.look(i);
        // The keypad's keys sit on one background of their own.
        const bool key = layout.keypad && !control.spots.empty() &&
                         control.spots[0].buttons >= button::mask(button::KEYPAD_FIRST);
        if (key && control.spots[0].buttons == button::mask(button::KEYPAD_FIRST)) {
            const float corner = control.rect.width() / 2 + (control.rect.left - layout.keypad->left);
            paint.surface(*layout.keypad, skin.base, false, corner);
        }

        if (control.kind == Control::Kind::Stick) {
            paint.circle(scaled(control.rect, skin.stickRing), skin.base, false);
            const Point at = squareToCircle(look.stick);
            const float travel = control.rect.width() * skin.stickTravel;
            Rect cap = scaled(control.rect, skin.stickCap);
            cap = {cap.left + at.x * travel, cap.top - at.y * travel, cap.right + at.x * travel, cap.bottom - at.y * travel};
            // The cap keeps its colour while held, so it stays easy to see where it is.
            paint.button(cap, nullptr, -1, false, false);
            continue;
        }

        if (control.rows) {
            for (size_t row = 0; row + 2 < control.spots.size(); row += 3) {
                paint.capsule(control.spots[row].rect, control.spots[row + 2].rect);
            }
        } else if (!key) {
            paint.circle(control.rect, skin.base, false);
        }

        for (const auto& spot : control.spots) {
            if (spot.composite) continue;
            const int ownLabel = spot.label.empty() ? -1 : label++;
            const bool active = (highlights.active & spot.buttons) != 0;
            const bool pressed = active || (look.pressed & spot.buttons) != 0;
            const bool halo = active || (control.kind == Control::Kind::Buttons && (highlights.turbo & spot.buttons) != 0);
            // Keys fill their place: they have no rim.
            const Rect place = key ? inset(spot.rect, -skin.buttonInset * density) : spot.rect;
            paint.button(place, &spot, ownLabel, pressed, halo);
        }
        for (const auto& spot : control.spots) {
            if (spot.composite) {
                paint.circle(spot.rect, skin.composite, (look.pressed & spot.buttons) == spot.buttons);
            }
        }
    }
}

} // namespace lemuroid::touch
