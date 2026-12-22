// SPDX-License-Identifier: GPL-3.0-or-later

#include "engine.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace lemuroid::touch {

namespace {

constexpr float PI = 3.14159265358979f;

/** How far outside a control a touch still presses it, in dp. */
constexpr float NEAR_MISS = 12;
/** A finger keeps its button until another one is closer by this much, in control radiuses. */
constexpr float SPOT_MARGIN = 0.05f;
/** The middle of a d-pad presses nothing; once a direction is held, only a smaller part of it. */
constexpr float DEAD_ZONE = 0.158f, HELD_DEAD_ZONE = 0.12f;
/** How wide each diagonal is, in degrees (the four directions share the rest). 45: all eight alike. */
constexpr float DIAGONAL_DEGREES = 36;
/** A d-pad finger keeps its direction until it's this far into the next one, in degrees. */
constexpr float DIRECTION_MARGIN = 4;

float distance(float x, float y) { return std::sqrt(x * x + y * y); }

/** From the control's middle, in its radiuses. */
Point inControl(const Control& control, float x, float y) {
    const float radius = std::max(control.rect.width() / 2, 1.0f);
    return {(x - control.rect.centerX()) / radius, (y - control.rect.centerY()) / radius};
}

/** A round range as the square one games expect: a full diagonal push reaches both axes' ends. */
Point circleToSquare(Point p) {
    const float length = distance(p.x, p.y);
    if (length > 1) p = {p.x / length, p.y / length};
    const float u2 = p.x * p.x, v2 = p.y * p.y, k = 2 * std::sqrt(2.0f);
    auto root = [](float value) { return std::sqrt(std::max(value, 0.0f)); };
    return {0.5f * (root(2 + u2 - v2 + p.x * k) - root(2 + u2 - v2 - p.x * k)),
            0.5f * (root(2 - u2 + v2 + p.y * k) - root(2 - u2 + v2 - p.y * k))};
}

Point directionVector(uint32_t buttons) {
    auto on = [&](int id) { return (buttons & button::mask(id)) != 0 ? 1.0f : 0.0f; };
    return {on(button::RIGHT) - on(button::LEFT), on(button::DOWN) - on(button::UP)};
}

} // namespace

int Engine::controlAt(float x, float y, bool slidingOnly) const {
    // The last ones are on top (the keypad).
    for (int i = static_cast<int>(layout_.controls.size()) - 1; i >= 0; i--) {
        const auto& control = layout_.controls[i];
        if (slidingOnly && !control.slides) continue;
        const Point p = inControl(control, x, y);
        if (distance(p.x, p.y) <= 1) return i;
    }
    return NONE;
}

int Engine::nearestControl(float x, float y) const {
    int nearest = NONE;
    float best = NEAR_MISS * density_;
    for (int i = 0; i < static_cast<int>(layout_.controls.size()); i++) {
        const auto& control = layout_.controls[i];
        if (!control.nearMisses) continue;
        const float outside =
                distance(x - control.rect.centerX(), y - control.rect.centerY()) - control.rect.width() / 2;
        if (outside <= best) {
            best = outside;
            nearest = i;
        }
    }
    return nearest;
}

int Engine::spotAt(const Control& control, const Finger& finger) const {
    const Point p = inControl(control, finger.x, finger.y);
    int nearest = NONE;
    float best = 0;
    for (int i = 0; i < static_cast<int>(control.spots.size()); i++) {
        const auto& spot = control.spots[i];
        float away = std::max(distance(p.x - spot.anchor.x, p.y - spot.anchor.y) - spot.radius, 0.0f);
        if (i == finger.spot) away -= SPOT_MARGIN;
        if (nearest == NONE || away < best) {
            best = away;
            nearest = i;
        }
    }
    return nearest;
}

int Engine::directionAt(const Control& control, const Finger& finger) const {
    const Point p = inControl(control, finger.x, finger.y);
    if (distance(p.x, p.y) < (finger.spot == NONE ? DEAD_ZONE : HELD_DEAD_ZONE)) return NONE;
    const float angle = std::atan2(p.y, p.x) * 180 / PI;
    int nearest = NONE;
    float best = 0;
    // Spots: right, down, left, up (0, 90, 180, 270 degrees), then the diagonals after each.
    for (int i = 0; i < static_cast<int>(control.spots.size()); i++) {
        const bool diagonal = i >= 4;
        const float middle = static_cast<float>(i % 4) * 90 + (diagonal ? 45 : 0);
        const float half = !control.diagonals ? 45 : diagonal ? DIAGONAL_DEGREES / 2 : 45 - DIAGONAL_DEGREES / 2;
        // How far past the direction's own range the finger is (negative: inside it).
        float past = std::abs(std::remainder(angle - middle, 360.0f)) - half;
        if (i == finger.spot) past -= 2 * DIRECTION_MARGIN; // the next one gets closer as fast as this one gets away
        if (nearest == NONE || past < best) {
            best = past;
            nearest = i;
        }
    }
    return nearest;
}

void Engine::track(Finger& finger) {
    if (finger.control == SCREEN || finger.control == NONE) {
        // A finger that landed beside the buttons can still slide onto one, unless it may be
        // playing on the game's own touchscreen.
        if (layout_.touchscreen) return;
        const int control = controlAt(finger.x, finger.y, true);
        if (control == NONE) return;
        finger.control = control;
        finger.spot = NONE;
    }
    const Control* control = &layout_.controls[finger.control];
    if (control->slides) {
        // It keeps its button wherever it goes, until it's on another one.
        const int other = controlAt(finger.x, finger.y, true);
        if (other != NONE && other != finger.control) {
            finger.control = other;
            finger.spot = NONE;
            control = &layout_.controls[other];
        }
    }
    if (control->kind == Control::Kind::Buttons) {
        finger.spot = spotAt(*control, finger);
    } else if (control->kind == Control::Kind::Cross) {
        finger.spot = directionAt(*control, finger);
    }
}

Engine::Changes Engine::setLayout(Layout layout, float density) {
    density_ = density;
    if (layout.controls.size() > MAX_CONTROLS) layout.controls.resize(MAX_CONTROLS);
    for (auto& finger : fingers_) {
        if (!finger.down || finger.control < 0) continue;
        const int key = layout_.controls[finger.control].key;
        const auto kind = layout_.controls[finger.control].kind;
        auto same = std::find_if(layout.controls.begin(), layout.controls.end(),
                                 [&](const Control& c) { return c.key == key && c.kind == kind; });
        if (same == layout.controls.end()) {
            // Its control is gone: it does nothing more until it's lifted.
            finger.down = false;
        } else {
            finger.control = static_cast<int>(same - layout.controls.begin());
            if (finger.spot >= static_cast<int>(same->spots.size())) finger.spot = NONE;
        }
    }
    layout_ = std::move(layout);
    looks_.fill({});
    auto changes = update();
    changes.look = true;
    return changes;
}

Engine::Changes Engine::setRemaps(const std::array<int8_t, 16>& remaps) {
    remaps_ = remaps;
    return update();
}

Engine::Changes Engine::setTilt(const Tilt& tilt) {
    tilt_ = tilt;
    return update();
}

Engine::Changes Engine::down(int finger, float x, float y, int64_t time) {
    if (finger < 0 || finger >= MAX_FINGERS) return {};
    auto& f = fingers_[finger];
    f = {};
    f.down = true;
    f.order = ++order_;
    f.x = f.startX = x;
    f.y = f.startY = y;
    f.control = controlAt(x, y, false);
    if (f.control == NONE && !layout_.touchscreen) f.control = nearestControl(x, y);
    if (f.control == NONE) f.control = SCREEN;
    if (f.control >= 0 && layout_.controls[f.control].kind == Control::Kind::Stick) {
        const int key = layout_.controls[f.control].key;
        f.stickPressed = key == lastStickKey_ && time - lastStickTime_ < DOUBLE_TAP_MILLIS;
        lastStickKey_ = key;
        lastStickTime_ = time;
    }
    track(f);
    return update();
}

Engine::Changes Engine::move(int finger, float x, float y) {
    if (finger < 0 || finger >= MAX_FINGERS) return {};
    auto& f = fingers_[finger];
    if (!f.down || (f.x == x && f.y == y)) return {};
    f.x = x;
    f.y = y;
    track(f);
    return update();
}

Engine::Changes Engine::up(int finger) {
    if (finger < 0 || finger >= MAX_FINGERS) return {};
    fingers_[finger].down = false;
    return update();
}

Engine::Changes Engine::cancel() {
    for (auto& finger : fingers_) finger.down = false;
    return update();
}

bool Engine::screenTouch(Point& out) const {
    const Finger* first = nullptr;
    for (const auto& finger : fingers_) {
        if (finger.down && finger.control == SCREEN && (first == nullptr || finger.order < first->order)) first = &finger;
    }
    if (first == nullptr) return false;
    out = {first->x, first->y};
    return true;
}

Engine::Changes Engine::update() {
    Changes changes;
    std::array<Look, MAX_CONTROLS> looks{};
    // The finger that moves each d-pad and stick: the last one to land on it.
    std::array<const Finger*, MAX_CONTROLS> mover{};
    uint32_t held = 0, directions = 0;
    int sticks = 0;

    for (const auto& finger : fingers_) {
        if (!finger.down || finger.control < 0) continue;
        const auto& control = layout_.controls[finger.control];
        if (control.kind == Control::Kind::Buttons) {
            if (finger.spot != NONE) looks[finger.control].pressed |= control.spots[finger.spot].buttons;
        } else {
            const Finger*& last = mover[finger.control];
            if (last == nullptr || finger.order > last->order) last = &finger;
        }
    }

    Pad pad;
    bool dpadTilted = tilt_.dpad, stickTilted = tilt_.stick != 0;
    // A finger on a d-pad or stick wins over the tilt on the same one.
    auto moveStick = [&](bool left, Point value) {
        (left ? pad.leftX : pad.rightX) = value.x;
        (left ? pad.leftY : pad.rightY) = value.y;
    };
    for (size_t i = 0; i < layout_.controls.size(); i++) {
        const auto& control = layout_.controls[i];
        const Finger* finger = mover[i];
        const bool movesDpad = control.direction == Direction::Dpad || control.direction == Direction::DpadAndLeftStick;
        if (control.kind == Control::Kind::Buttons) {
            held |= looks[i].pressed;
            for (const auto& spot : control.spots) {
                if (!spot.composite) looks[i].pressed |= tilt_.buttons & spot.buttons;
            }
        } else if (control.kind == Control::Kind::Cross) {
            uint32_t pressed = finger != nullptr && finger->spot != NONE ? control.spots[finger->spot].buttons : 0;
            directions = directions * 16 + (pressed >> button::UP);
            if (finger != nullptr && movesDpad) dpadTilted = false;
            if (finger == nullptr && movesDpad && tilt_.dpad) {
                pressed = (tilt_.x > 0.5f ? button::mask(button::RIGHT) : 0) |
                          (tilt_.x < -0.5f ? button::mask(button::LEFT) : 0) |
                          (tilt_.y > 0.5f ? button::mask(button::UP) : 0) |
                          (tilt_.y < -0.5f ? button::mask(button::DOWN) : 0);
            }
            looks[i].pressed = pressed;
            if (movesDpad) pad.buttons |= pressed;
            if (control.direction != Direction::Dpad) {
                const int stick = control.direction == Direction::RightStick ? 2 : 1;
                if (finger != nullptr && stick == tilt_.stick) stickTilted = false;
                moveStick(control.direction != Direction::RightStick, directionVector(pressed));
            }
        } else {
            const int stick = control.direction == Direction::LeftStick ? 1 : 2;
            if (finger != nullptr) {
                sticks++;
                const float radius = std::max(control.rect.width() / 2, 1.0f);
                const Point value = circleToSquare({(finger->x - finger->startX) / radius,
                                                    (finger->startY - finger->y) / radius});
                looks[i].stick = value;
                if (finger->stickPressed) held |= control.stickButton;
                if (stick == tilt_.stick) stickTilted = false;
                moveStick(stick == 1, {value.x, -value.y});
            } else if (stick == tilt_.stick) {
                looks[i].stick = {tilt_.x, tilt_.y};
            }
        }
    }
    if (dpadTilted) {
        pad.buttons |= (tilt_.x > 0.5f ? button::mask(button::RIGHT) : 0) |
                       (tilt_.x < -0.5f ? button::mask(button::LEFT) : 0) |
                       (tilt_.y > 0.5f ? button::mask(button::UP) : 0) |
                       (tilt_.y < -0.5f ? button::mask(button::DOWN) : 0);
    }
    if (stickTilted) moveStick(tilt_.stick == 1, {tilt_.x, -tilt_.y});

    // Vibration, for fingers only: buttons first, then directions, then a stick being taken.
    if (held != (held_ & ~tiltHeld_)) {
        const bool more = std::popcount(held) >= std::popcount(held_ & ~tiltHeld_);
        (more ? changes.pressFeedback : changes.releaseFeedback) = true;
    } else if (directions != touchedDirections_) {
        const bool more = std::popcount(directions) >= std::popcount(touchedDirections_);
        (more ? changes.pressFeedback : changes.releaseFeedback) = true;
    } else if (sticks != touchedSticks_) {
        (sticks > touchedSticks_ ? changes.pressFeedback : changes.releaseFeedback) = true;
    }
    touchedDirections_ = directions;
    touchedSticks_ = sticks;
    tiltHeld_ = tilt_.buttons & ~held;
    held |= tilt_.buttons;

    // A button goes where it was going when it was pressed: to the game, or to the app.
    const uint32_t pressed = held & ~held_, released = held_ & ~held;
    const uint32_t toApp = ~button::PAD_MASK | appButtons_;
    changes.appPressed = pressed & toApp;
    changes.appReleased = released & heldByApp_;
    heldByApp_ = (heldByApp_ & held) | changes.appPressed;
    held_ = held;

    for (int id = 0; id < 16; id++) {
        if (((held & ~heldByApp_) & button::mask(id)) == 0) continue;
        if (remaps_[id] >= 0 && remaps_[id] < 16) pad.buttons |= button::mask(remaps_[id]);
    }
    changes.pad = !(pad == pad_);
    pad_ = pad;
    changes.look = looks != looks_;
    looks_ = looks;
    return changes;
}

} // namespace lemuroid::touch
