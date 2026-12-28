// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QWindow>

#include <vector>

#include "touchcontrols.h"

namespace app {

/** The part of the window the game is drawn in, by the player's thread. */
class GameView : public QWindow {
    Q_OBJECT

public:
    /** [openGl]: or another one, that needs nothing from Qt. A window can only have one in its life. */
    GameView(bool openGl, bool vsync);
    QSize pixels() const { return size() * devicePixelRatio(); }
    /** Pixels for a 1/160 of an inch: buttons for fingers are as big on every screen. */
    float density() const;

signals:
    void resized();
    void uncovered();
    /** Places from 0 to 1. */
    void mouse(float x, float y, bool down, bool moved);
    void doubleClicked();
    /** With no button down. */
    void hovered(float x, float y);
    void rightClicked(float x, float y);
    /** Lines, up is more. */
    void wheeled(float x, float y, float lines);
    /** Empty: the system took the fingers. */
    void touched(const std::vector<app::TouchPoint>& points, qint64 milliseconds);

protected:
    void exposeEvent(QExposeEvent*) override { if (isExposed()) emit uncovered(); }
    void resizeEvent(QResizeEvent*) override { emit resized(); }
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void touchEvent(QTouchEvent* event) override;

private:
    void send(const QMouseEvent& event, bool down, bool moved);
};

} // namespace app
