// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "gameview.h"

#include <QMouseEvent>
#include <QSurfaceFormat>

namespace app {

GameView::GameView() {
    setSurfaceType(QWindow::OpenGLSurface);
    auto format = QSurfaceFormat::defaultFormat();
    setFormat(format);
}

void GameView::send(const QMouseEvent& event, bool down, bool moved) {
    if (width() <= 0 || height() <= 0) return;
    emit mouse(float(event.position().x() / width()), float(event.position().y() / height()), down, moved);
}

void GameView::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) send(*event, true, false);
}

void GameView::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) send(*event, false, false);
}

void GameView::mouseMoveEvent(QMouseEvent* event) {
    if ((event->buttons() & Qt::LeftButton) != 0) send(*event, true, true);
}

void GameView::mouseDoubleClickEvent(QMouseEvent* event) {
    // Also the second press of two quick taps on a touch screen.
    if (event->button() != Qt::LeftButton) return;
    send(*event, true, false);
    emit doubleClicked();
}

} // namespace app
