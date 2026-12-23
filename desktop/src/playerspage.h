// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QWidget>

#include <vector>

#include "controls.h"

class QLabel;
class QVBoxLayout;

namespace app {

class Keyboards;
class Settings;

/** Which player each gamepad and keyboard is. */
class PlayersPage : public QWidget {
    Q_OBJECT

public:
    PlayersPage(Settings& settings, const Keyboards& keyboards, const std::vector<Controls::Gamepad>& gamepads, QWidget* parent = nullptr);

    void setGamepads(const std::vector<Controls::Gamepad>& gamepads);
    /** A button or key was pressed on it: Controls::Gamepad::key, or a keyboard's id. */
    void showUsed(const QString& id);

signals:
    void changed();

private:
    struct Row {
        QString id;
        QLabel* mark;
    };

    void refresh();

    Settings& settings;
    const Keyboards& keyboards;
    std::vector<Controls::Gamepad> gamepads;
    QWidget* table = nullptr;
    /** Where the table goes. */
    QVBoxLayout* place;
    std::vector<Row> rows;
    QString last;
};

} // namespace app
