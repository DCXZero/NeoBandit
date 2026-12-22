// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QWidget>

#include <optional>
#include <utility>
#include <vector>

#include "controls.h"
#include "settings.h"

class QComboBox;
class QLabel;
class QPushButton;
class QScrollArea;

namespace app {

/** What each key does, for the help window. */
QString keysHelp(const Bindings& keys);

/** The settings of the keyboard and gamepads: click a button, then press the key for it. */
class ControlsPage : public QWidget {
    Q_OBJECT

public:
    ControlsPage(Settings& settings, const std::vector<Controls::Gamepad>& gamepads, QWidget* parent = nullptr);
    ~ControlsPage() override;

    void setGamepads(const std::vector<Controls::Gamepad>& gamepads);
    /** The gamepad button that listen() asked for. */
    void gamepadPressed(int code);
    /** Stops waiting for a key. */
    void cancel();

signals:
    void changed();
    /** Waits for a button of this kind of gamepad; empty: no more. */
    void listen(const QString& gamepadId);

protected:
    bool eventFilter(QObject* object, QEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    /** Empty: the keyboard. */
    QString device() const;
    void showDevice();
    void showCodes();
    void wait(Action action, size_t index);
    void choose(int code);
    void store();

    Settings& settings;
    Bindings bindings;
    std::optional<std::pair<Action, size_t>> waiting;
    QComboBox* devices;
    QWidget* playerRow;
    QScrollArea* list;
    QLabel* message;
    /** The PlayStation's own keys: gamepads don't need them. */
    std::vector<QWidget*> onlyKeyboard;
    /** Two for each action. */
    std::vector<QPushButton*> places;
    std::vector<QPushButton*> removers;
};

} // namespace app
