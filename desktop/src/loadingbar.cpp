// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "loadingbar.h"

#include <QElapsedTimer>
#include <QPainter>
#include <QPixmap>
#include <QTimerEvent>

#include <algorithm>
#include <cmath>

#include "loading/loading.h"

namespace app {

namespace loading = lemuroid::loading;

namespace {

/** The small one: the bar, and the room around it for its glow. */
constexpr int BAR = 5, ROOM = 8, WIDE = 160;
/** A dialog's raccoon. */
constexpr int RACCOON = 64;

/** The same for all of them. */
double now() {
    static const QElapsedTimer since = [] { QElapsedTimer timer; timer.start(); return timer; }();
    return double(since.elapsed()) / 1000;
}

void paintRound(QPainter& painter, const QRectF& box, const QBrush& brush) {
    painter.setBrush(brush);
    const auto round = std::min(box.width(), box.height()) / 2;
    painter.drawRoundedRect(box, round, round);
}

/** [left], [right]: of the light, from 0 to 1. [room]: how far its glow may go. */
void paintBar(QPainter& painter, const QRectF& bar, qreal left, qreal right, qreal room, bool dark) {
    painter.setPen(Qt::NoPen);
    paintRound(painter, bar, dark ? QColor(255, 255, 255, 28) : QColor(0, 0, 0, 26));
    if (right <= left) return;
    QLinearGradient colors(bar.topLeft(), bar.topRight());
    colors.setColorAt(0, QColor(dark ? loading::CYAN : loading::CYAN_ON_LIGHT));
    colors.setColorAt(1, QColor(loading::PURPLE));
    const auto high = bar.height();
    const QRectF light(bar.left() + bar.width() * left, bar.top(), std::max(high, bar.width() * (right - left)), high);
    const auto before = painter.opacity();
    for (int i = loading::GLOWS - 1; i >= 0; i--) {
        const auto glow = loading::glow(i, !dark);
        const auto away = glow.away * std::min(high, room / loading::GLOW_FAR);
        painter.setOpacity(before * glow.opacity);
        paintRound(painter, light.adjusted(-away, -away, away, away), colors);
    }
    painter.setOpacity(before);
    paintRound(painter, light, colors);
    // As if it was made of glass.
    const QRectF shine = light.adjusted(high * 0.12, high * 0.08, -high * 0.12, -high * 0.48);
    QLinearGradient white(shine.topLeft(), shine.bottomLeft());
    white.setColorAt(0, QColor(255, 255, 255, 166));
    white.setColorAt(1, QColor(255, 255, 255, 32));
    paintRound(painter, shine, white);
}

/** [size]: in pixels. */
const QPixmap& headFor(int size) {
    static QPixmap head;
    if (head.width() != size) head = QPixmap::fromImage(QImage(":/loading.png").scaledToWidth(size, Qt::SmoothTransformation));
    return head;
}

} // namespace

qreal loadingHeight(qreal size) { return size * loading::HIGH; }

void paintLoading(QPainter& painter, const QRectF& place, qreal size, bool dark) {
    const auto moment = loading::at(now());
    const QPointF corner(place.center().x() - size / 2, place.center().y() - loadingHeight(size) / 2);
    painter.save();
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    painter.save();
    painter.translate(corner + QPointF(size * (loading::TURN_X + moment.headX), size * (loading::TURN_Y + moment.headY)));
    painter.rotate(moment.turn);
    painter.translate(-size * loading::TURN_X, -size * loading::TURN_Y);
    const auto& head = headFor(int(std::lround(size * painter.device()->devicePixelRatio())));
    painter.drawPixmap(QRectF(0, 0, size, size * loading::HEAD_HIGH), head, QRectF(head.rect()));
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::white);
    for (const auto eye : {loading::LEFT_EYE, loading::RIGHT_EYE}) {
        painter.drawEllipse(QPointF(size * (eye + moment.eyesX), size * (loading::EYE_TOP + moment.eyesY)), size * loading::EYE_WIDE, size * loading::EYE_HIGH * moment.eyesOpen);
    }
    painter.restore();
    const auto high = size * loading::BAR_HIGH;
    paintBar(painter, {corner.x(), corner.y() + size * (loading::HEAD_HIGH + loading::GAP), size, high}, moment.left, moment.right, high * loading::GLOW_FAR, dark);
    painter.restore();
}

LoadingBar::LoadingBar(Kind kind, QWidget* parent) : QProgressBar(parent), kind(kind) {
    setTextVisible(false);
    if (kind == Kind::Bar) setFixedSize(sizeHint());
}

QSize LoadingBar::sizeHint() const {
    if (kind == Kind::Bar) return {WIDE + 2 * ROOM, BAR + 2 * ROOM};
    const int around = int(std::ceil(RACCOON * loading::BAR_HIGH * loading::GLOW_FAR));
    return {RACCOON + 2 * around, int(std::ceil(loadingHeight(RACCOON))) + 2 * around};
}

void LoadingBar::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const bool dark = palette().color(QPalette::Window).lightness() < 128, known = maximum() > minimum();
    if (kind == Kind::Raccoon) {
        paintLoading(painter, rect(), RACCOON, dark);
    } else {
        const auto bar = QRectF(rect()).adjusted(ROOM, ROOM, -ROOM, -ROOM);
        if (known) {
            const auto done = std::clamp(qreal(value() - minimum()) / (maximum() - minimum()), 0.0, 1.0);
            const bool mirrored = layoutDirection() == Qt::RightToLeft;
            if (done > 0) paintBar(painter, bar, mirrored ? 1 - done : 0, mirrored ? 1 : done, ROOM, dark);
            else paintBar(painter, bar, 0, 0, ROOM, dark);
        } else {
            const auto moment = loading::at(now());
            paintBar(painter, bar, moment.left, moment.right, ROOM, dark);
        }
    }
    // Hidden, it isn't painted, and rests.
    if ((kind == Kind::Raccoon || !known) && !next.isActive()) next.start(LOADING_STEP, Qt::PreciseTimer, this);
}

void LoadingBar::timerEvent(QTimerEvent* event) {
    if (event->timerId() != next.timerId()) return QProgressBar::timerEvent(event);
    next.stop();
    update();
}

} // namespace app
