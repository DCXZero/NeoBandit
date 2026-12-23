// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QPixmap>
#include <QWidget>

#include <array>
#include <vector>

#include "controls.h"

class QPainter;

namespace app {

/** PlayStation's cross, circle, square or triangle, [size] from its middle to its edge. False: [label] isn't one of them. */
bool drawSymbol(QPainter& painter, const QString& label, QPointF place, double size, const QColor& color);

/** [html] with PlayStation's symbols drawn, a line tall: many fonts have them in odd sizes. */
QString withSymbols(QString html, const QFont& font, const QColor& color);

/** A gamepad whose sticks move and buttons light up with the real one, to try it. */
class GamepadPicture : public QWidget {
    Q_OBJECT

public:
    explicit GamepadPicture(QWidget* parent = nullptr);

    void setConnected(bool connected);
    void setState(const Controls::GamepadState& state);
    /** Buttons to show, by the numbers of Bindings: as if they were pressed. */
    void setShown(const std::vector<int>& codes);
    /** What's written on the bottom, right, left and top buttons. */
    void setLabels(const std::array<QString, 4>& labels);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    bool connected = false;
    Controls::GamepadState state;
    std::vector<int> shown;
    std::array<QString, 4> labels;
    /** At the size and sharpness they're shown. */
    QPixmap body, stick;
};

} // namespace app
