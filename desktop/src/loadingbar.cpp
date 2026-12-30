// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "loadingbar.h"

#include <QElapsedTimer>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QPixmap>
#include <QTimerEvent>

#include <algorithm>
#include <cmath>

#include "loading/loading.h"
#include "translate.h"
#include "texts.h"

namespace app {

namespace loading = lemuroid::loading;

namespace {

/** The small one: the bar, and the room around it for its glow. */
constexpr int BAR = 5, ROOM = 8, WIDE = 160;
/** A dialog's raccoon. */
constexpr int RACCOON = 64;
/** In an ActivityView: before how much is done, and over the bar. */
constexpr int PERCENT_GAP = 20, BAR_GAP = 3;

QString percentOf(int done, int all) { return QLocale().toString(std::clamp(int(qint64(done) * 100 / all), 0, 100)) + QLocale().percent(); }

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

void paintLoading(QPainter& painter, const QRectF& place, qreal size, bool dark, qreal done) {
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
    const bool known = done >= 0, mirrored = painter.layoutDirection() == Qt::RightToLeft;
    const auto left = known ? (mirrored ? 1 - done : 0) : moment.left, right = known ? (mirrored ? 1 : done) : moment.right;
    paintBar(painter, {corner.x(), corner.y() + size * (loading::HEAD_HIGH + loading::GAP), size, high}, left, right, high * loading::GLOW_FAR, dark);
    painter.restore();
}

LoadingBar::LoadingBar(Kind kind, QWidget* parent) : QProgressBar(parent), kind(kind) {
    setTextVisible(false);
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
    const auto done = known ? std::clamp(qreal(value() - minimum()) / (maximum() - minimum()), 0.0, 1.0) : -1;
    if (kind == Kind::Raccoon) {
        painter.setLayoutDirection(layoutDirection());
        paintLoading(painter, rect(), RACCOON, dark, done);
    } else {
        const auto bar = QRectF(rect()).adjusted(ROOM, ROOM, -ROOM, -ROOM);
        if (known) {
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

ActivityView::ActivityView(QWidget* parent) : QWidget(parent), name(new QLabel(this)), percent(new QLabel(this)), bar(new LoadingBar(LoadingBar::Kind::Bar, this)) {
    auto bold = percent->font();
    bold.setWeight(QFont::DemiBold);
    percent->setFont(bold);
    percent->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    hide();
}

void ActivityView::setActivity(const QString& text, int done, int all) {
    if (isHidden() && !text.isEmpty()) {
        // The language may be another one now.
        longest = 0;
        for (const auto& each : activityTexts()) longest = std::max(longest, name->fontMetrics().horizontalAdvance(each));
        updateGeometry();
    }
    name->setText(text);
    percent->setText(all > 0 ? percentOf(done, all) : QString());
    bar->setRange(0, all);
    bar->setValue(done);
    setVisible(!text.isEmpty());
}

QSize ActivityView::sizeHint() const {
    const int high = name->fontMetrics().height();
    return {longest + PERCENT_GAP + percent->fontMetrics().horizontalAdvance(percentOf(1, 1)) + 2 * ROOM, high + BAR_GAP + BAR + ROOM};
}

void ActivityView::resizeEvent(QResizeEvent*) {
    // The bar's room for its glow goes under the text.
    const int high = name->fontMetrics().height(), wide = width() - 2 * ROOM, last = percent->fontMetrics().horizontalAdvance(percentOf(1, 1));
    const bool mirrored = layoutDirection() == Qt::RightToLeft;
    name->setGeometry(mirrored ? ROOM + last : ROOM, 0, wide - last, high);
    percent->setGeometry(mirrored ? ROOM : ROOM + wide - last, 0, last, high);
    bar->setGeometry(0, high + BAR_GAP - ROOM, width(), BAR + 2 * ROOM);
    bar->lower();
}

QStringList activityTexts() {
    const QString many = "8888";
    return {text("update_checking"), tl("Looking for games: %1").arg(many), tl("Syncing with Google Drive"), tl("Importing artwork..."),
            tl("Downloading cheats: %1 of %2").arg(many, many), tl("Downloading covers: %1 of %2").arg(many, many)};
}

} // namespace app
