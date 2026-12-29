// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QBasicTimer>
#include <QProgressBar>

class QPainter;

namespace app {

/** The loading animation (native/shared/src/loading), now: the raccoon [size] wide over its bar, in the middle of [place]. */
void paintLoading(QPainter& painter, const QRectF& place, qreal size, bool dark);
/** How high it is. */
qreal loadingHeight(qreal size);
/** Between two pictures of it, in milliseconds. */
constexpr int LOADING_STEP = 16;

/** The animation's bar. When it's known how much there is to do (its range isn't 0, 0), it's lit as far as it's done. */
class LoadingBar : public QProgressBar {
    Q_OBJECT

public:
    enum class Kind { Bar, Raccoon };
    explicit LoadingBar(Kind kind = Kind::Bar, QWidget* parent = nullptr);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent* event) override;
    void timerEvent(QTimerEvent* event) override;

private:
    const Kind kind;
    QBasicTimer next;
};

} // namespace app
