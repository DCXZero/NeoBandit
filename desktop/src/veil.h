// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QDialog>
#include <QProgressDialog>
#include <QTimer>

namespace app {

class LoadingBar;

/**
 * Fades the whole app window out, to dark or light as the theme, with something in the middle. A window of its own: the game's picture
 * is one too, and nothing inside the app's window can be over it.
 */
class Veil : public QDialog {
    Q_OBJECT

public:
    explicit Veil(QWidget* window);

protected:
    /** As the theme. */
    bool dark() const;
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    void follow();
};

/** For work that everything else has to wait for: its text, the loading animation and maybe a button, over a veil on [window]. */
class WaitDialog : public QProgressDialog {
    Q_OBJECT

public:
    /** [button]: null: none. */
    WaitDialog(const QString& text, const QString& button, QWidget* window);
    void setVisible(bool visible) override;
    /** [all]: 0 when it isn't known. */
    void setDone(int done, int all);

private:
    WaitDialog(const QString& text, const QString& button, Veil* veil);

    Veil* veil;
    LoadingBar* bar;
};

/** While a game or the full-screen UI opens. Only the middle, with the raccoon, is drawn again. */
class LoadingVeil : public Veil {
    Q_OBJECT

public:
    explicit LoadingVeil(QWidget* window);
    /** Not at once: most open right away, and it would only be a flash. */
    void begin();
    void end();

protected:
    void paintEvent(QPaintEvent* event) override;
    /** The game is on its way: Escape and Enter do nothing here. */
    void reject() override {}

private:
    /** How wide the raccoon is: in full screen, bigger on bigger screens, as all of that UI. */
    int size() const;
    QRect box() const;

    QTimer start, next;
};

} // namespace app
