// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QPixmap>

#include <vector>

#include "veil.h"

class QFrame;
class QListWidget;

namespace app {

/** A place for a save state, as its lists show it. */
struct StateSlot {
    /** Session's: from 0, or an autosave. */
    int slot = 0;
    QString name;
    /** When it was saved, or that it's empty. */
    QString when;
    QPixmap picture;
    /** Empty: there is none. */
    QString pictureFile = {};
    bool used = false;
    /** The autosave isn't for the user to write. */
    bool choosable = true;
    /** The autosave's: those of the sessions before. */
    std::vector<StateSlot> earlier = {};
};

/** The game's states with their pictures, in the middle of the darkened window. The game waits. */
class StatesDialog : public Veil {
    Q_OBJECT

public:
    /** [current]: chosen at first. */
    StatesDialog(const std::vector<StateSlot>& states, bool toLoad, int current, QWidget* window);

signals:
    void chosen(int slot);

protected:
    void mousePressEvent(QMouseEvent* event) override;
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    void choose();
    /** The earlier autosaves, where they were asked for. */
    void showEarlier(const QPoint& place);

    QFrame* card;
    QListWidget* list;
    const std::vector<StateSlot> states;
};

} // namespace app
