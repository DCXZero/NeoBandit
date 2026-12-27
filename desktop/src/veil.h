// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QDialog>
#include <QTimer>

namespace app {

/**
 * Darkens the whole app window, with something in the middle. A window of its own: the game's picture
 * is one too, and nothing inside the app's window can be over it.
 */
class Veil : public QDialog {
    Q_OBJECT

public:
    explicit Veil(QWidget* window);

protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    void follow();
};

/** While a game or the full-screen UI opens. Only the small circle in the middle is drawn again. */
class LoadingVeil : public Veil {
    Q_OBJECT

public:
    explicit LoadingVeil(QWidget* window);
    /** Not at once: most open right away, and it would only be a flash. */
    void begin(const QString& text);
    void end();
    const QString& shownText() const { return text; }

protected:
    void paintEvent(QPaintEvent* event) override;
    /** The game is on its way: Escape and Enter do nothing here. */
    void reject() override {}

private:
    QRect circle() const;

    QTimer start, turn;
    QString text;
    int angle = 0;
};

} // namespace app
