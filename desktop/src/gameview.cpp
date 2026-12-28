// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "gameview.h"

#include <QMouseEvent>
#include <QScreen>
#include <QSurfaceFormat>

#include <algorithm>

namespace app {

GameView::GameView(bool openGl, bool vsync) {
    // The others only need a plain window: Qt has no part in them.
    setSurfaceType(openGl ? QWindow::OpenGLSurface : QWindow::RasterSurface);
    if (!openGl) return;
    auto format = QSurfaceFormat::defaultFormat();
    if (!vsync) format.setSwapInterval(0);
    setFormat(format);
}

float GameView::density() const {
    const auto ratio = float(devicePixelRatio());
    // Some screens (televisions, virtual ones) don't know their size.
    const auto inch = screen() != nullptr ? float(screen()->physicalDotsPerInch()) * ratio : 0;
    return std::clamp(inch / 160, 0.75f * ratio, 1.5f * ratio);
}

void GameView::touchEvent(QTouchEvent* event) {
    // Accepted, it isn't a mouse's too.
    event->accept();
    std::vector<TouchPoint> points;
    if (event->type() != QEvent::TouchCancel) {
        if (width() <= 0 || height() <= 0) return;
        for (const auto& point : event->points()) {
            if (point.state() == QEventPoint::Stationary) continue;
            using Does = TouchPoint::Does;
            const auto does = point.state() == QEventPoint::Pressed ? Does::Down : point.state() == QEventPoint::Released ? Does::Up : Does::Move;
            points.push_back({point.id(), does, float(point.position().x() / width()), float(point.position().y() / height())});
        }
        if (points.empty()) return;
    }
    emit touched(points, qint64(event->timestamp()));
}

void GameView::send(const QMouseEvent& event, bool down, bool moved) {
    if (width() <= 0 || height() <= 0) return;
    emit mouse(float(event.position().x() / width()), float(event.position().y() / height()), down, moved);
}

void GameView::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) send(*event, true, false);
    else if (event->button() == Qt::RightButton && width() > 0 && height() > 0) emit rightClicked(float(event->position().x() / width()), float(event->position().y() / height()));
}

void GameView::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) send(*event, false, false);
}

void GameView::mouseMoveEvent(QMouseEvent* event) {
    if ((event->buttons() & Qt::LeftButton) != 0) send(*event, true, true);
    else if (width() > 0 && height() > 0) emit hovered(float(event->position().x() / width()), float(event->position().y() / height()));
}

void GameView::wheelEvent(QWheelEvent* event) {
    constexpr float NOTCH = 120;
    if (width() > 0 && height() > 0) emit wheeled(float(event->position().x() / width()), float(event->position().y() / height()), float(event->angleDelta().y()) / NOTCH);
}

void GameView::mouseDoubleClickEvent(QMouseEvent* event) {
    // Also the second press of two quick taps on a touch screen.
    if (event->button() != Qt::LeftButton) return;
    send(*event, true, false);
    emit doubleClicked();
}

} // namespace app
