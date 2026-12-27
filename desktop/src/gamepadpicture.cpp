// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "gamepadpicture.h"
#include "translate.h"

#include <QBuffer>
#include <QPainter>
#include <QPainterPath>

#include <cmath>

namespace app {

namespace {

// Places in the picture that scripts/gamepad/make.py starts from.
constexpr QRectF PICTURE {110, 30, 1124, 700};
constexpr double MIDDLE = 671.5;
constexpr double HEIGHT = 260;
constexpr QPointF LEFT_STICK {507.7, 465}, RIGHT_STICK {835.3, 465};
constexpr double STICK = 65, STICK_MOVES = 26;
/** Bottom, right, left, top: SDL's order. */
constexpr std::array<QPointF, 4> FACE {{{998, 374}, {1076, 296}, {917, 296}, {998, 218}}};
constexpr double FACE_RADIUS = 38;
/** Without a gamepad. */
constexpr double DIM = 0.45;

QPainterPath closed(std::initializer_list<QPointF> points) {
    QPainterPath path;
    path.addPolygon(QPolygonF(QList<QPointF>(points)));
    path.closeSubpath();
    return path;
}

QPainterPath circle(QPointF place, double radius) {
    QPainterPath path;
    path.addEllipse(place, radius, radius);
    return path;
}

QPainterPath pill(QPointF place) {
    QPainterPath path;
    path.addRoundedRect(QRectF(place.x() - 33, place.y() - 15, 66, 30), 14, 14);
    return path;
}

/** The right half is the left one, mirrored. */
QPainterPath mirrored(const QPainterPath& path) { return QTransform(-1, 0, 0, 1, 2 * MIDDLE, 0).map(path); }

QPainterPath trigger() {
    return closed({{276, 108}, {278, 99}, {290, 80}, {304, 62}, {316, 54}, {342, 45}, {378, 39}, {396, 40}, {407, 47}, {414, 60}, {423, 87}, {386, 84}, {350, 88}, {314, 98}});
}

QPainterPath shoulder() {
    return closed({{250, 155}, {256, 128}, {264, 118}, {276, 110}, {314, 98}, {350, 89}, {386, 84.5}, {414, 86}, {424, 90}, {427, 100}, {427, 118}, {422, 123}, {370, 126}, {334, 131}, {298, 139}, {262, 151}});
}

QPainterPath arm(int turns) {
    QPainterPath path;
    path.addRoundedRect(QRectF(-29, -91, 58, 70), 10, 10);
    path = path.united(closed({{-29, -40}, {29, -40}, {29, -24}, {0, 0}, {-29, -24}}));
    return QTransform().translate(345.5, 296).rotate(90 * turns).map(path);
}

struct Button {
    int button;
    QPainterPath shape;
};

const std::vector<Button>& allButtons() {
    static const std::vector<Button> all = {
        {SDL_GAMEPAD_BUTTON_SOUTH, circle(FACE[0], FACE_RADIUS)}, {SDL_GAMEPAD_BUTTON_EAST, circle(FACE[1], FACE_RADIUS)},
        {SDL_GAMEPAD_BUTTON_WEST, circle(FACE[2], FACE_RADIUS)}, {SDL_GAMEPAD_BUTTON_NORTH, circle(FACE[3], FACE_RADIUS)},
        {SDL_GAMEPAD_BUTTON_DPAD_UP, arm(0)}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, arm(1)}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, arm(2)}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, arm(3)},
        {SDL_GAMEPAD_BUTTON_BACK, pill({567, 296})}, {SDL_GAMEPAD_BUTTON_START, pill({776, 296})}, {SDL_GAMEPAD_BUTTON_GUIDE, circle({673, 369}, 35)},
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, shoulder()}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, mirrored(shoulder())},
    };
    return all;
}

/** Lit from inside: the picture's own shades still show. */
void light(QPainter& painter, const QPainterPath& shape, QColor color) {
    painter.setBrush(Qt::NoBrush);
    for (const double width : {30.0, 20.0, 11.0}) {
        color.setAlpha(45);
        painter.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPath(shape);
    }
    color.setAlpha(215);
    painter.fillPath(shape, color);
}

/** PlayStation's, or an empty path. Drawn: each font has them in sizes of its own. */
QPainterPath symbol(const QString& label, double size) {
    QPainterPath path;
    // They look the same size with these.
    if (label == "\u25CB") path.addEllipse(QPointF(0, 0), size, size);
    if (label == "\u25A1") path.addRect(QRectF(-size * 0.88, -size * 0.88, size * 1.76, size * 1.76));
    if (label == "\u25B3") path = closed({{0, -size * 1.1}, {size * 1.08, size * 0.77}, {-size * 1.08, size * 0.77}});
    if (label == "\u2715") {
        const double end = size * 0.85;
        path.moveTo(-end, -end);
        path.lineTo(end, end);
        path.moveTo(end, -end);
        path.lineTo(-end, end);
    }
    return path;
}

QString percent(float value) { return QString("%1%").arg(std::lround(value * 100)); }

} // namespace

bool drawSymbol(QPainter& painter, const QString& label, QPointF place, double size, const QColor& color) {
    const auto path = symbol(label, size);
    if (path.isEmpty()) return false;
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(color, size * 0.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawPath(path.translated(place));
    return true;
}

QString withSymbols(QString html, const QFont& font, const QColor& color) {
    const int side = QFontMetrics(font).ascent() + 2;
    for (const QString label : {"\u2715", "\u25A1", "\u25CB", "\u25B3"}) {
        if (!html.contains(label)) continue;
        // Sharp on every screen.
        constexpr int SHARP = 3;
        QImage image(QSize(side, side) * SHARP, QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        drawSymbol(painter, label, QPointF(side, side) * SHARP / 2, side * SHARP * 0.34, color);
        painter.end();
        QBuffer file;
        image.save(&file, "PNG");
        html.replace(label, QString("<img src=\"data:image/png;base64,%1\" width=\"%2\" height=\"%2\" style=\"vertical-align: middle\">").arg(QString::fromLatin1(file.data().toBase64())).arg(side));
    }
    return html;
}

/** Its points, from the picture's corner. */
static std::vector<bigscreen::Point> pointsOf(const QPainterPath& path, QPointF from) {
    // Round also at 4K.
    constexpr double SHARP = 3;
    auto points = path.toFillPolygon(QTransform::fromScale(SHARP, SHARP));
    // The first one again: it's closed anyway.
    if (points.isClosed()) points.removeLast();
    std::vector<bigscreen::Point> all;
    for (const auto& point : points) all.push_back({float(point.x() / SHARP - from.x()), float(point.y() / SHARP - from.y())});
    return all;
}

std::shared_ptr<const bigscreen::GamepadShapes> gamepadShapes() {
    static const auto all = [] {
        const auto from = PICTURE.topLeft();
        const auto point = [&](QPointF place) { return bigscreen::Point {float(place.x() - from.x()), float(place.y() - from.y())}; };
        auto shapes = std::make_shared<bigscreen::GamepadShapes>();
        shapes->body = {0, 0, float(PICTURE.width()), float(PICTURE.height())};
        for (const auto& [button, shape] : allButtons()) shapes->buttons[button] = pointsOf(shape, from);
        shapes->triggers = {pointsOf(trigger(), from), pointsOf(mirrored(trigger()), from)};
        shapes->sticks = {point(LEFT_STICK), point(RIGHT_STICK)};
        shapes->stick = pointsOf(circle({0, 0}, STICK), {0, 0});
        shapes->stickSize = float(STICK);
        shapes->stickMoves = float(STICK_MOVES);
        for (size_t i = 0; i < FACE.size(); i++) shapes->face[i] = point(FACE[i]);
        shapes->faceSize = float(FACE_RADIUS);
        return shapes;
    }();
    return all;
}

bigscreen::GamepadView::Label gamepadLabel(const QString& label) {
    bigscreen::GamepadView::Label made {.text = label.toStdString()};
    const auto path = symbol(label, FACE_RADIUS * 0.5);
    if (path.isEmpty()) return made;
    if (label == "\u2715") {
        const auto lines = path.toSubpathPolygons();
        const auto points = [&](int line) {
            std::vector<bigscreen::Point> all;
            for (const auto& each : lines[line]) all.push_back({float(each.x()), float(each.y())});
            return all;
        };
        made.line = points(0);
        made.other = points(1);
    } else {
        made.line = pointsOf(path, {0, 0});
        made.closed = true;
    }
    return made;
}

GamepadPicture::GamepadPicture(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setAccessibleName(tl("Gamepad test"));
}

QSize GamepadPicture::sizeHint() const { return {int(std::ceil(HEIGHT * PICTURE.width() / PICTURE.height())), int(HEIGHT) + 2 * fontMetrics().lineSpacing() + 10}; }

void GamepadPicture::setConnected(bool now) {
    if (connected == now) return;
    connected = now;
    state = {};
    update();
}

void GamepadPicture::setState(const Controls::GamepadState& now) {
    if (!connected || state == now) return;
    state = now;
    update();
}

void GamepadPicture::setShown(const std::vector<int>& codes) {
    if (shown == codes) return;
    shown = codes;
    update();
}

void GamepadPicture::setLabels(const std::array<QString, 4>& now) {
    if (labels == now) return;
    labels = now;
    update();
}

void GamepadPicture::paintEvent(QPaintEvent*) {
    auto state = this->state;
    // A stick that is shown is also lit: a tilt alone is easy to miss.
    std::array<bool, 2> litSticks {};
    for (const int code : shown) {
        if (code < FIRST_AXIS_CODE) {
            if (code >= 0 && code < 32) state.buttons |= uint32_t(1) << code;
            continue;
        }
        const int axis = (code - FIRST_AXIS_CODE) / 2;
        if (axis >= int(state.axes.size())) continue;
        state.axes[size_t(axis)] = (code - FIRST_AXIS_CODE) % 2 != 0 ? 1 : -1;
        if (axis <= SDL_GAMEPAD_AXIS_RIGHTY) litSticks[axis >= SDL_GAMEPAD_AXIS_RIGHTX ? 1 : 0] = true;
    }
    const double scale = HEIGHT / PICTURE.height(), ratio = devicePixelRatioF();
    const auto sized = [&](QPixmap& picture, const char* file, QSizeF size) {
        const auto pixels = (size * scale * ratio).toSize();
        if (picture.size() == pixels) return;
        picture = QPixmap::fromImage(QImage(file).scaled(pixels, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    };
    sized(body, ":/gamepad/body.png", PICTURE.size());
    sized(stick, ":/gamepad/stick.png", QSizeF(STICK * 2, STICK * 2));

    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const double left = (width() - PICTURE.width() * scale) / 2;
    if (!connected) painter.setOpacity(DIM);
    painter.save();
    painter.translate(left, 0);
    painter.scale(scale, scale);
    painter.translate(-PICTURE.topLeft());
    painter.drawPixmap(PICTURE, body, QRectF(body.rect()));

    // Without a gamepad only what's shown is bright.
    if (!shown.empty()) painter.setOpacity(1);
    const auto accent = palette().color(QPalette::Highlight);
    for (const auto& [button, shape] : allButtons()) if (state.down(button)) light(painter, shape, accent);
    for (const bool right : {false, true}) {
        // Filled from below, as far as it's pressed.
        const auto pressed = state.axes[right ? SDL_GAMEPAD_AXIS_RIGHT_TRIGGER : SDL_GAMEPAD_AXIS_LEFT_TRIGGER];
        if (pressed > 0.01f) {
            const auto shape = right ? mirrored(trigger()) : trigger();
            const auto box = shape.boundingRect();
            painter.save();
            painter.setClipRect(box.adjusted(-20, box.height() * (1 - pressed), 20, pressed > 0.98f ? 20 : 0).adjusted(0, pressed > 0.98f ? -20 : 0, 0, 0));
            light(painter, shape, accent);
            painter.restore();
        }
        const QPointF tilt(state.axes[right ? SDL_GAMEPAD_AXIS_RIGHTX : SDL_GAMEPAD_AXIS_LEFTX], state.axes[right ? SDL_GAMEPAD_AXIS_RIGHTY : SDL_GAMEPAD_AXIS_LEFTY]);
        const auto place = (right ? RIGHT_STICK : LEFT_STICK) + tilt * STICK_MOVES;
        const bool lit = litSticks[right ? 1 : 0] || state.down(right ? SDL_GAMEPAD_BUTTON_RIGHT_STICK : SDL_GAMEPAD_BUTTON_LEFT_STICK);
        if (lit) light(painter, circle(place, STICK), accent);
        if (!connected) painter.setOpacity(lit ? 1 : DIM);
        painter.drawPixmap(QRectF(place.x() - STICK, place.y() - STICK, STICK * 2, STICK * 2), stick, QRectF(stick.rect()));
        if (!shown.empty()) painter.setOpacity(1);
        if (lit) {
            auto over = accent;
            over.setAlpha(150);
            painter.fillPath(circle(place, STICK), over);
        }
    }
    auto letters = font();
    letters.setBold(true);
    for (size_t i = 0; i < FACE.size(); i++) {
        if (!connected) painter.setOpacity(state.down(int(i)) ? 1 : DIM);
        const auto color = state.down(int(i)) ? palette().color(QPalette::HighlightedText) : QColor(0xe4, 0xe6, 0xea);
        if (drawSymbol(painter, labels[i], FACE[i], FACE_RADIUS * 0.5, color)) continue;
        letters.setPixelSize(int(FACE_RADIUS * (labels[i].size() > 1 ? 0.8 : 1.15)));
        painter.setFont(letters);
        painter.setPen(color);
        painter.drawText(QRectF(FACE[i].x() - 50, FACE[i].y() - 50, 100, 100), Qt::AlignCenter, labels[i]);
    }
    painter.restore();
    painter.setOpacity(1);

    if (!connected) {
        painter.setFont(font());
        painter.setPen(palette().color(QPalette::Text));
        painter.drawText(QRectF(0, HEIGHT + 6, width(), height() - HEIGHT), Qt::AlignHCenter | Qt::AlignTop, tl("Connect a gamepad to try it here"));
        return;
    }
    // Numbers show a worn stick that doesn't come back to the middle.
    painter.setPen(palette().color(QPalette::PlaceholderText));
    const auto& axes = state.axes;
    const auto numbers = [&](const char* name, int x, int y, int trigger) {
        return QString("%1  %2\nStick  %3, %4").arg(name, percent(axes[size_t(trigger)]), percent(axes[size_t(x)]), percent(axes[size_t(y)]));
    };
    painter.drawText(QRectF(0, HEIGHT + 6, width() / 2.0, height() - HEIGHT), Qt::AlignLeft | Qt::AlignTop, numbers("L2", SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY, SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
    painter.drawText(QRectF(width() / 2.0, HEIGHT + 6, width() / 2.0, height() - HEIGHT), Qt::AlignRight | Qt::AlignTop, numbers("R2", SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
}

} // namespace app
