// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QBasicTimer>
#include <QProgressBar>
#include <QStringList>

class QLabel;
class QPainter;

namespace app {

/** The loading animation (native/shared/src/loading), now: the raccoon [size] wide over its bar, in the middle of [place].
 *  [done]: from 0 to 1, when it's known. */
void paintLoading(QPainter& painter, const QRectF& place, qreal size, bool dark, qreal done = -1);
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

/** What goes on, and how much of it is done, over its bar. As wide for each: the longest one fits. */
class ActivityView : public QWidget {
    Q_OBJECT

public:
    explicit ActivityView(QWidget* parent = nullptr);
    /** [text]: nothing: it hides. [all]: 0 when it isn't known. */
    void setActivity(const QString& text, int done, int all);
    int done() const { return bar->value(); }
    /** 0 when it isn't known. */
    int all() const { return bar->maximum(); }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    QLabel* name;
    QLabel* percent;
    LoadingBar* bar;
    int longest = 0;
};

/** The longest that each activity's text gets, in the app's language. */
QStringList activityTexts();

} // namespace app
