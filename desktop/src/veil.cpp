// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "veil.h"

#include <QPaintEvent>
#include <QPainter>

#include <algorithm>

namespace app {

namespace {

constexpr int DARKNESS = 178;
constexpr int CIRCLE = 44;

} // namespace

Veil::Veil(QWidget* window) : QDialog(window, Qt::Dialog | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint) {
    setAttribute(Qt::WA_TranslucentBackground);
    window->installEventFilter(this);
    follow();
}

void Veil::follow() { setGeometry({parentWidget()->mapToGlobal(QPoint(0, 0)), parentWidget()->size()}); }

bool Veil::eventFilter(QObject* object, QEvent* event) {
    if (object == parentWidget() && (event->type() == QEvent::Move || event->type() == QEvent::Resize)) follow();
    return QDialog::eventFilter(object, event);
}

void Veil::paintEvent(QPaintEvent* event) {
    QPainter painter(this);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(event->rect(), QColor(0, 0, 0, DARKNESS));
}

LoadingVeil::LoadingVeil(QWidget* window) : Veil(window) {
    // The app's window keeps the keyboard, and can still be closed.
    setAttribute(Qt::WA_ShowWithoutActivating);
    setWindowFlag(Qt::WindowDoesNotAcceptFocus);
    start.setSingleShot(true);
    start.setInterval(200);
    connect(&start, &QTimer::timeout, this, [this] {
        show();
        turn.start(33);
    });
    connect(&turn, &QTimer::timeout, this, [this] {
        angle = (angle + 12) % 360;
        update(circle().adjusted(-4, -4, 4, 4));
    });
}

void LoadingVeil::begin() {
    if (!isVisible()) start.start();
}

void LoadingVeil::end() {
    start.stop();
    turn.stop();
    hide();
}

QRect LoadingVeil::circle() const { return {(width() - CIRCLE) / 2, (height() - CIRCLE) / 2, CIRCLE, CIRCLE}; }

void LoadingVeil::paintEvent(QPaintEvent* event) {
    Veil::paintEvent(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(24, 24, 24));
    painter.drawRoundedRect(circle().adjusted(-24, -24, 24, 24), 12, 12);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 255, 255, 50), 4));
    painter.drawEllipse(circle());
    painter.setPen(QPen(palette().color(QPalette::Accent), 4, Qt::SolidLine, Qt::RoundCap));
    painter.drawArc(circle(), -angle * 16, 100 * 16);
}

} // namespace app
