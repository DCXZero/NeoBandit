// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QDialog>
#include <QPixmap>

#include <functional>
#include <vector>

class QFrame;
class QLabel;
class QListWidget;
class QVBoxLayout;

namespace app {

struct MenuItem {
    /** From resources/icons; may be empty. */
    QString icon;
    QString text;
    /** In the icon's place, bigger: a state's. */
    QPixmap picture = {};
    /** At the other end of the row. */
    QString detail;
    /** Another page of the menu, instead of doing something. */
    std::function<std::vector<MenuItem>()> page = {};
    std::function<void()> does = {};
    /** The menu stays, to see what changed. */
    bool stays = false;
    /** Where the page starts. */
    bool chosen = false;
    /** Shown, but it does nothing. */
    bool disabled = false;
    /** Goes to the page before. */
    bool back = false;
    /** The title of its page, if it isn't its name. */
    QString pageTitle = {};
    /** Over the rows of its page, in red. */
    QString pageWarning = {};
    /** What its page changes shows in the game's picture. */
    bool pageSeesGame = false;
    /** Another page besides what it does, to the right or with the mouse's right button. */
    std::function<std::vector<MenuItem>()> more = {};
};

/** The menu over the game, for the keyboard, the mouse and gamepads. The game waits while it's open. */
class GameMenu : public QDialog {
    Q_OBJECT

public:
    /** [place]: the game's, on the screen. */
    GameMenu(const QString& title, const QString& system, std::function<std::vector<MenuItem>()> first, const QRect& place, QWidget* parent);

    /** What was chosen, once the menu is closed. */
    std::function<void()> takeChosen() { return std::exchange(chosen, {}); }

signals:
    /** The game shouldn't be dark, to see what the page does to it. */
    void gameSeen(bool seen);

public slots:
    /** A gamepad's button or stick, as in Bindings. */
    void gamepadPressed(int code);

protected:
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    struct Page {
        QString title;
        std::function<std::vector<MenuItem>()> items;
        int row = 0;
        QString warning = {};
        bool seesGame = false;
    };

    void show(int row);
    void move(int by);
    void choose();
    void openMore();
    /** To the page behind the row, if there's one. */
    void right();
    /** Nothing can be done with it. */
    bool isIdle(int row) const;
    void back();

    QLabel* heading;
    QVBoxLayout* texts;
    /** Null: the page has none. */
    QFrame* warning = nullptr;
    QListWidget* list;
    std::vector<Page> pages;
    std::vector<MenuItem> items;
    std::function<void()> chosen;
};

} // namespace app
