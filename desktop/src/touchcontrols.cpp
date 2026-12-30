// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "touchcontrols.h"

#include <QFont>
#include <QImage>
#include <QPainter>
#include <QRadialGradient>

#include <algorithm>
#include <cmath>

#include "controls.h"
#include "libretrodroid.h"
#include "theme.h"

namespace app {

using libretrodroid::LibretroDroid;
namespace touch = lemuroid::touch;

namespace {

/** As on Android: a slip on the menu's button doesn't open it. */
constexpr std::chrono::milliseconds MENU_HOLD {200};

/** In resources/touch, by touch::Icon. */
constexpr const char* ICONS[] = {
    nullptr, "up", "down", "left", "right", "alt_up", "alt_down", "alt_left", "alt_right",
    "start", "select", "coin", "menu", "fast_forward", "turbo", "keypad", "keyboard", "mic", "close_screen",
    "cross", "circle", "square", "triangle",
};

QImage canvas(int width, int height) {
    QImage image(std::max(1, width), std::max(1, height), QImage::Format_RGBA8888_Premultiplied);
    image.fill(Qt::transparent);
    return image;
}

/** A rectangle with round corners that fades from [blur] inside its edge to [blur] outside. */
QImage shadow(int width, int height, float radius, float blur, const QColor& color) {
    const int around = int(std::ceil(blur));
    auto image = canvas(width + 2 * around, height + 2 * around);
    const float halfWidth = float(width) / 2, halfHeight = float(height) / 2;
    radius = std::min({radius, halfWidth, halfHeight});
    for (int y = 0; y < image.height(); y++) {
        auto* line = image.scanLine(y);
        for (int x = 0; x < image.width(); x++) {
            const float overX = std::abs(float(x - around) + 0.5f - halfWidth) - halfWidth + radius;
            const float overY = std::abs(float(y - around) + 0.5f - halfHeight) - halfHeight + radius;
            const float away = std::hypot(std::max(overX, 0.0f), std::max(overY, 0.0f)) + std::min(std::max(overX, overY), 0.0f) - radius;
            const float t = std::clamp((away + blur) / (2 * blur), 0.0f, 1.0f);
            const float alpha = color.alphaF() * (1 - t * t * (3 - 2 * t));
            const float parts[] = {color.redF() * alpha, color.greenF() * alpha, color.blueF() * alpha, alpha};
            for (int i = 0; i < 4; i++) line[4 * x + i] = uchar(std::lround(parts[i] * 255));
        }
    }
    return image;
}

/** One color, stretched. */
bool isPlain(const touch::Shape& shape) {
    return shape.radius <= 0 && (shape.kind == touch::Shape::Kind::Fill || shape.kind == touch::Shape::Kind::Shadow);
}

/** How far a shape's picture goes past its rectangle. */
int around(const touch::Shape& shape) {
    if (shape.kind == touch::Shape::Kind::Shadow && shape.radius > 0) return int(std::ceil(shape.blur));
    return shape.kind == touch::Shape::Kind::Capsule ? int(std::ceil(shape.radius)) : 0;
}

QImage drawn(const touch::Shape& shape, int width, int height, const std::vector<std::string>& labels) {
    using Kind = touch::Shape::Kind;
    const auto color = QColor::fromRgba(shape.color);
    if (isPlain(shape)) {
        auto image = canvas(1, 1);
        image.fill(color);
        return image;
    }
    if (shape.kind == Kind::Shadow) return shadow(width, height, shape.radius, std::max(shape.blur, 0.5f), color);
    if (shape.kind == Kind::Icon) {
        const auto* name = size_t(shape.asset) < std::size(ICONS) ? ICONS[shape.asset] : nullptr;
        if (name == nullptr) return canvas(1, 1);
        const QImage mask(QString(":/touch/%1.png").arg(name));
        auto image = canvas(width, height);
        QPainter painter(&image);
        painter.setOpacity(color.alphaF());
        painter.drawImage(0, 0, tinted(mask.scaled(width, height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation), color));
        return image;
    }
    const int outside = around(shape);
    auto image = canvas(width + 2 * outside, height + 2 * outside);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    if (shape.kind == Kind::Label) {
        QFont font;
        font.setBold(true);
        font.setPixelSize(std::max(1, int(std::lround(shape.radius))));
        painter.setFont(font);
        painter.setPen(color);
        if (size_t(shape.asset) < labels.size()) painter.drawText(image.rect(), Qt::AlignCenter | Qt::TextDontClip, QString::fromStdString(labels[size_t(shape.asset)]));
    } else if (shape.kind == Kind::Capsule) {
        painter.setPen(QPen(color, 2 * shape.radius, Qt::SolidLine, Qt::RoundCap));
        const bool up = shape.rect.bottom < shape.rect.top, back = shape.rect.right < shape.rect.left;
        painter.drawLine(QPointF(outside + (back ? width : 0), outside + (up ? height : 0)), QPointF(outside + (back ? 0 : width), outside + (up ? 0 : height)));
    } else {
        painter.setPen(Qt::NoPen);
        const QRectF whole(image.rect());
        if (shape.kind == Kind::Halo) {
            // Strongest at the button's edge, just inside it and out from it.
            const qreal edge = shape.radius / (shape.radius + shape.blur);
            QRadialGradient light(whole.center(), shape.radius + shape.blur);
            auto none = color;
            none.setAlpha(0);
            light.setColorAt(0, none);
            light.setColorAt(edge * 0.85, none);
            light.setColorAt(edge, color);
            light.setColorAt(1, none);
            painter.setBrush(light);
            painter.drawEllipse(whole);
        } else {
            painter.setBrush(color);
            painter.drawRoundedRect(whole, shape.radius, shape.radius);
        }
    }
    return image;
}

} // namespace

void TouchControls::setGame(const GameFile* game, const lemuroid::input::Remaps& gameRemaps, bool touched) {
    hide();
    controller = nullptr;
    keypad.clear();
    keypadSticks = {};
    keypadShown = keysUsed = false;
    aspectRatio = 0;
    wants = {};
    if (game == nullptr) return;
    touchGame = game->system->hasTouchScreen;
    fastForwards = game->system->fastForwardSupport;
    for (const auto& port : game->config->controllers) {
        if (port.port == 0 && !port.configs.empty() && !port.configs.front().touchControllerId.empty()) controller = &port.configs.front();
    }
    keypad = lemuroid::input::keypadFor(game->core->id);
    const auto own = gameRemaps.find(0);
    for (int button = 0; button < int(remaps.size()); button++) {
        remaps[size_t(button)] = int8_t(button);
        if (own == gameRemaps.end()) continue;
        if (const auto other = own->second.find(button); other != own->second.end()) {
            remaps[size_t(button)] = int8_t(other->second == lemuroid::input::NO_BUTTON ? -1 : other->second);
        }
    }
    engine.setRemaps(remaps);
    if (touched && settings.enabled && !(touchGame && controls.hasGamepad())) show();
}

void TouchControls::setController(const lemuroid::catalog::ControllerConfig* now) {
    if (now == nullptr || now == controller || now->touchControllerId.empty()) return;
    controller = now;
    if (visible) lay();
}

void TouchControls::setSettings(const TouchSettings& now) {
    if (now == settings) return;
    settings = now;
    if (!settings.enabled) hide();
    if (visible) lay();
}

void TouchControls::resize(int newWidth, int newHeight, float newDensity) {
    width = newWidth;
    height = newHeight;
    density = newDensity > 0 ? newDensity : 1;
    if (visible) lay();
}

void TouchControls::show() {
    if (visible || controller == nullptr || width <= 0 || height <= 0) return;
    releaseAll();
    visible = true;
    lay();
}

void TouchControls::hide() {
    releaseAll();
    if (!visible) return;
    visible = false;
    LibretroDroid::getInstance().setViewport({0, 0, 1, 1});
    forget();
}

void TouchControls::otherUsed(bool keyboard) {
    keysUsed |= keyboard;
    if (visible) hide();
}

void TouchControls::lay() {
    touch::Screen screen;
    screen.width = float(width);
    screen.height = float(height);
    screen.density = density;
    screen.landscape = width > height;
    screen.overGame = controller->allowTouchOverlay;
    screen.sideMaxFraction = controller->landscapeSideMaxFraction.value_or(0);
    screen.aspectRatio = aspectRatio = LibretroDroid::getInstance().getAspectRatio();
    const auto own = settings.places.find(touch::preferenceKey(controller->touchControllerId, screen.landscape ? touch::Orientation::Landscape : touch::Orientation::Portrait));
    screen.settings = own != settings.places.end() ? own->second : touch::defaultSettings(0, 0, 0);
    screen.fastForwardButton = fastForwards && settings.fastForwardButton;
    screen.turboButton = settings.turboButton;
    screen.keypadButton = !keypad.empty();
    if (keypadShown) for (const auto& key : keypad) screen.keypad.push_back(key.label);
    screen.remaps = remaps;
    opacity = screen.settings.opacity;
    auto layout = touch::layOut(controller->touchControllerId, screen);
    const auto place = layout.viewport;
    if (screen.landscape && screen.overGame) corner.reset();
    else corner = {int(place.left), int(screen.height - place.bottom)};
    LibretroDroid::getInstance().setViewport({place.left / screen.width, place.top / screen.height, place.width() / screen.width, place.height() / screen.height});
    labels = touch::labels(layout);
    pictures.clear();
    changed = true;
    apply(engine.setLayout(std::move(layout), density));
}

int TouchControls::fingerOf(int64_t id, bool make) {
    auto place = std::ranges::find(fingers, id);
    if (place == fingers.end() && make && (place = std::ranges::find(fingers, FREE)) != fingers.end()) *place = id;
    return place == fingers.end() ? -1 : int(place - fingers.begin());
}

void TouchControls::touch(const TouchPoint& point, int64_t milliseconds, bool paused) {
    using Does = TouchPoint::Does;
    const bool down = point.does == Does::Down;
    if (!visible) {
        // The mouse doesn't bring them, and doesn't come here for the game's own touch screen (see Controls).
        if (point.id == TouchPoint::MOUSE) return;
        const bool forGame = touchGame && (!settings.enabled || keysUsed || controls.hasGamepad());
        if (forGame) {
            if (down && screenFinger == FREE && !paused) screenFinger = point.id;
            if (point.id != screenFinger) return;
            if (point.does != Does::Up) return sendScreen(point.x, point.y);
            screenFinger = FREE;
            releaseScreen();
        } else if (down && settings.enabled) {
            // This finger only shows them: it can't have aimed at what wasn't there.
            show();
        }
        return;
    }
    const float x = point.x * float(width), y = point.y * float(height);
    const int finger = fingerOf(point.id, down);
    if (finger < 0) return;
    if (point.does == Does::Up) fingers[size_t(finger)] = FREE;
    if (paused) {
        // Only the menu, which has what goes on with the game. Its finger does nothing more.
        fingers[size_t(finger)] = FREE;
        if (!down) return;
        for (const auto& control : engine.layout().controls) {
            const bool on = std::hypot(x - control.rect.centerX(), y - control.rect.centerY()) <= control.rect.width() / 2;
            if (on && !control.spots.empty() && control.spots[0].buttons == touch::button::mask(touch::button::MENU)) wants.menu = true;
        }
        return;
    }
    engine.setAppButtons(controls.turboButtons());
    apply(down ? engine.down(finger, x, y, milliseconds) : point.does == Does::Move ? engine.move(finger, x, y) : engine.up(finger));
}

void TouchControls::releaseAll() {
    fingers.fill(FREE);
    screenFinger = FREE;
    if (visible) apply(engine.cancel());
    menuSince.reset();
    releaseScreen();
}

void TouchControls::apply(const touch::Engine::Changes& changes) {
    changed |= changes.look;
    if (changes.pad) {
        const auto& pad = engine.pad();
        LibretroDroid::getInstance().setTouchPad(pad.buttons, pad.leftX, pad.leftY, pad.rightX, pad.rightY);
    }
    if (touchGame) {
        touch::Point at;
        if (engine.screenTouch(at)) sendScreen(at.x / float(width), at.y / float(height));
        else releaseScreen();
    }
    bool layAgain = false;
    for (int button = 0; button < touch::button::COUNT; button++) {
        const auto mask = touch::button::mask(button);
        if ((changes.appPressed & mask) != 0) appButton(button, true, layAgain);
        if ((changes.appReleased & mask) != 0) appButton(button, false, layAgain);
    }
    if (layAgain) lay();
}

void TouchControls::appButton(int button, bool pressed, bool& layAgain) {
    if (button < RETROPAD_BUTTONS) {
        controls.touchButton(button, pressed);
    } else if (button == touch::button::TURBO) {
        // Held, with it any button turns its turbo on or off.
        controls.touchTurbo(pressed);
    } else if (button == touch::button::MENU) {
        menuSince = pressed ? std::optional(Clock::now()) : std::nullopt;
    } else if (button == touch::button::FAST_FORWARD) {
        wants.fastForward |= pressed;
    } else if (button == touch::button::KEYPAD) {
        if (!pressed) return;
        keypadShown = !keypadShown;
        layAgain = true;
    } else if (const auto index = size_t(button - touch::button::KEYPAD_FIRST); index < keypad.size()) {
        const auto& key = keypad[index];
        using Kind = lemuroid::input::KeypadKey::Kind;
        if (key.kind == Kind::Button) {
            controls.keypadButton(key.code, pressed);
        } else if (key.kind == Kind::Stick) {
            const auto [x, y] = keypadSticks.onKey(keypad, int(index), pressed);
            controls.keypadStick(key.code == lemuroid::input::STICK_LEFT, x, y);
        } else {
            LibretroDroid::getInstance().onKeyboardEvent(pressed, unsigned(key.code), unsigned(key.code));
        }
    }
}

void TouchControls::sendScreen(float x, float y) {
    screenTouched = true;
    LibretroDroid::getInstance().onTouchEvent(x * 2 - 1, y * 2 - 1);
}

void TouchControls::releaseScreen() {
    if (!std::exchange(screenTouched, false)) return;
    LibretroDroid::getInstance().onTouchEvent(-10, -10);
}

void TouchControls::update(Clock::time_point now) {
    if (!visible) return;
    if (menuSince && now - *menuSince >= MENU_HOLD) {
        menuSince.reset();
        wants.menu = true;
    }
    // Games change it while they play.
    if (LibretroDroid::getInstance().getAspectRatio() != aspectRatio) lay();
}

const libretrodroid::Picture* TouchControls::pictureOf(libretrodroid::Graphics& graphics, const Shape& shape) {
    const bool plain = isPlain(shape);
    const auto size = [&](float length) { return plain ? 1 : int(std::lround(std::abs(length))); };
    // A quarter of a pixel is nothing: a stick that moves is always the same picture.
    const auto rounded = [](float length) { return int(std::lround(length * 4)); };
    const int w = size(shape.rect.width()), h = size(shape.rect.height());
    auto& picture = pictures[{int(shape.kind), w, h, rounded(shape.radius), rounded(shape.blur), shape.color, shape.asset}];
    if (!picture) {
        const auto image = drawn(shape, w, h, labels);
        picture = graphics.createPicture(unsigned(image.width()), unsigned(image.height()), libretrodroid::PixelFormat::RGBA8, false);
        picture->upload(image.constBits(), size_t(image.bytesPerLine()));
    }
    return picture.get();
}

void TouchControls::draw(libretrodroid::Graphics& graphics, bool fastForward) {
    if (!visible) return;
    touch::Highlights now;
    now.turbo = controls.turboButtons(false);
    now.active = (fastForward ? touch::button::mask(touch::button::FAST_FORWARD) : 0) | (keypadShown ? touch::button::mask(touch::button::KEYPAD) : 0);
    if (changed || now.turbo != lights.turbo || now.active != lights.active) {
        touch::draw(engine, touch::lemuroidClassic(), density, opacity, now, shapes);
        lights = now;
        changed = false;
    }
    for (const auto& shape : shapes) {
        const auto* picture = pictureOf(graphics, shape);
        const bool plain = isPlain(shape);
        const int outside = around(shape);
        const int w = plain ? int(std::ceil(shape.rect.width())) : int(picture->width), h = plain ? int(std::ceil(shape.rect.height())) : int(picture->height);
        const int left = int(std::lround(std::min(shape.rect.left, shape.rect.right))) - outside;
        const int top = int(std::lround(std::min(shape.rect.top, shape.rect.bottom))) - outside;
        if (w > 0 && h > 0) graphics.drawOver(*picture, {left, height - top - h, unsigned(w), unsigned(h)}, 1);
    }
}

void TouchControls::forget() {
    pictures.clear();
    changed = true;
}

} // namespace app
