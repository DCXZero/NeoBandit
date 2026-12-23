// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QDialog>

#include <vector>

#include "controls.h"

class QGridLayout;
class QLabel;

namespace app {

class Keyboards;
class Settings;

/** Which player each gamepad and keyboard is. */
class PlayersDialog : public QDialog {
    Q_OBJECT

public:
    PlayersDialog(Settings& settings, const Keyboards& keyboards, const std::vector<Controls::Gamepad>& gamepads, QWidget* parent);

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
    std::vector<Row> rows;
    QString last;
};

} // namespace app
