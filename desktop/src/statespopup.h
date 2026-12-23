// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QFrame>
#include <QPixmap>

#include <vector>

class QListWidget;

namespace app {

/** A place for a save state, as its lists show it. */
struct StateSlot {
    /** Session's: from 0, or AUTOSAVE. */
    int slot = 0;
    QString name;
    /** When it was saved, or that it's empty. */
    QString when;
    QPixmap picture;
    bool used = false;
};

/** The game's states with their pictures, under the button that opens it. It closes by itself, and deletes itself. */
class StatesPopup : public QFrame {
    Q_OBJECT

public:
    /** [onlyUsed]: the empty ones can't be chosen. [current]: chosen at first. */
    StatesPopup(const std::vector<StateSlot>& states, bool onlyUsed, int current, QWidget* parent);
    /** With its top left corner here, or as near as it fits on the screen. */
    void openAt(const QPoint& place);

signals:
    void chosen(int slot);
    void closed();

protected:
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    void choose();

    QListWidget* list;
};

} // namespace app
