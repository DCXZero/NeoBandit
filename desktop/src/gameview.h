// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QWindow>

namespace app {

/** The part of the window the game is drawn in, by the player's thread. */
class GameView : public QWindow {
    Q_OBJECT

public:
    /** [vulkan]: for Vulkan. A window can only have one of the two in its life. */
    explicit GameView(bool vulkan);
    QSize pixels() const { return size() * devicePixelRatio(); }

signals:
    void resized();
    void uncovered();
    /** Places from 0 to 1. */
    void mouse(float x, float y, bool down, bool moved);
    void doubleClicked();

protected:
    void exposeEvent(QExposeEvent*) override { if (isExposed()) emit uncovered(); }
    void resizeEvent(QResizeEvent*) override { emit resized(); }
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    void send(const QMouseEvent& event, bool down, bool moved);
};

} // namespace app
