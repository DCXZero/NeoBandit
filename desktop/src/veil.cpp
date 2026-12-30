// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "veil.h"

#include <QPaintEvent>
#include <QPainter>

#include <algorithm>

#include "loadingbar.h"

namespace app {

namespace {

/** On dark, what's behind the FPS and messages in a game, too (see overlay.cpp): Tailwind CSS's neutral-950. On light, the page's color. */
constexpr QColor DARK {10, 10, 10, 230}, LIGHT {243, 243, 243, 230};
constexpr int RACCOON = 96;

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
    painter.fillRect(event->rect(), dark() ? DARK : LIGHT);
}

bool Veil::dark() const { return palette().color(QPalette::Window).lightness() < 128; }

WaitDialog::WaitDialog(const QString& text, const QString& button, QWidget* window) : WaitDialog(text, button, new Veil(window)) {}

WaitDialog::WaitDialog(const QString& text, const QString& button, Veil* veil) : QProgressDialog(text, button, 0, 0, veil), veil(veil), bar(new LoadingBar(LoadingBar::Kind::Raccoon)) {
    connect(this, &QObject::destroyed, veil, &QObject::deleteLater);
    setBar(bar);
    setWindowModality(Qt::ApplicationModal);
    // Only the work's end closes it.
    setAutoClose(false);
}

// Not with setValue(), which lets other events come in between.
void WaitDialog::setDone(int done, int all) {
    bar->setRange(0, all);
    bar->setValue(done);
}

void WaitDialog::setVisible(bool visible) {
    veil->setVisible(visible);
    QProgressDialog::setVisible(visible);
}

LoadingVeil::LoadingVeil(QWidget* window) : Veil(window) {
    // The app's window keeps the keyboard, and can still be closed.
    setAttribute(Qt::WA_ShowWithoutActivating);
    setWindowFlag(Qt::WindowDoesNotAcceptFocus);
    start.setSingleShot(true);
    start.setInterval(200);
    connect(&start, &QTimer::timeout, this, [this] {
        show();
        next.start(LOADING_STEP);
    });
    next.setTimerType(Qt::PreciseTimer);
    connect(&next, &QTimer::timeout, this, [this] { update(box()); });
}

void LoadingVeil::begin() {
    if (!isVisible()) start.start();
}

void LoadingVeil::end() {
    start.stop();
    next.stop();
    hide();
}

int LoadingVeil::size() const { return parentWidget()->isFullScreen() ? std::max(RACCOON, height() * RACCOON / 720) : RACCOON; }

QRect LoadingVeil::box() const {
    const int wide = size() * 3 / 2, high = int(loadingHeight(size())) + size() / 2;
    return {(width() - wide) / 2, (height() - high) / 2, wide, high};
}

void LoadingVeil::paintEvent(QPaintEvent* event) {
    Veil::paintEvent(event);
    QPainter painter(this);
    paintLoading(painter, box(), size(), dark());
}

} // namespace app
