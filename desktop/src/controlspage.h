// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QHash>
#include <QImage>
#include <QWidget>

#include <array>
#include <optional>
#include <vector>

#include "catalog/catalog.h"
#include "controls.h"
#include "settings.h"

class QButtonGroup;
class QComboBox;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QScrollArea;
class QStackedWidget;

namespace app {

class GamepadPicture;

/** A line of the controls: what it's called, and the actions its keys and its gamepad buttons do. */
struct ControlRow {
    QString name;
    std::optional<Action> key, button;
    /** False: this console doesn't have it. */
    bool used = true;
};
struct ControlSection {
    QString title;
    std::vector<ControlRow> rows;
};
/** The games' buttons. Always the same rows, so that nothing moves from a console to another. Null: any console. */
std::vector<ControlSection> buttonSections(const lemuroid::catalog::GameSystem* system);
/** On a gamepad's bottom, right, left and top buttons: what they do on this console. */
std::array<QString, 4> faceLabels(const lemuroid::catalog::GameSystem* system, const Bindings& buttons);
/** What the app does. */
std::vector<ControlSection> shortcutSections();
/** Said when a key is taken from another action: "Up" alone could be three things. */
QString fullName(Action action, const QString& name);
/** Of a key, or a gamepad's button. */
QString codeName(bool keyboard, int code);
/** The name of a gamepad button's picture in resources/buttons; empty: there's none. */
QString buttonPictureName(int code);
/** One of those pictures, its white parts in this color. Null: it isn't there. */
QImage buttonPicture(const QString& file, QRgb color);

/** What each key does, for the help window. */
QString keysHelp(const Bindings& keys);

/**
 * The settings of the keyboard and gamepads, side by side: click a button, then press the key for it. The
 * games' buttons, called as the chosen console does and always in the same places; the app's shortcuts; and
 * the players. Next to them, a picture of the gamepad that moves with it and shows where each button is.
 */
class ControlsPage : public QWidget {
    Q_OBJECT

public:
    /** [system]: whose buttons are shown at first; null: every one. */
    ControlsPage(Settings& settings, const std::vector<Controls::Gamepad>& gamepads, const lemuroid::catalog::GameSystem* system, QWidget* parent = nullptr);
    ~ControlsPage() override;

    /** What is in the players' tab. */
    void setPlayers(QWidget* page);
    /** After the others. */
    void addTab(const QString& name, QWidget* page);
    void setGamepads(const std::vector<Controls::Gamepad>& gamepads);
    /** The gamepad button that listen() asked for. */
    void gamepadPressed(int code);
    /** What the gamepad that watch() asked for does. */
    void gamepadState(const Controls::GamepadState& state);
    /** Stops waiting for a key. */
    void cancel();

signals:
    void changed();
    /** Waits for a button of this kind of gamepad; empty: no more. */
    void listen(const QString& gamepadId);
    /** Wants to know what this kind of gamepad does; empty: no more. */
    void watch(const QString& gamepadId);

protected:
    bool eventFilter(QObject* object, QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    struct Place {
        Action action;
        bool keyboard;
        QString name;
        QPushButton* button;
        bool used;
    };
    struct Wait {
        Action action;
        bool keyboard;
        /** Next to what it has, instead of in its place. */
        bool add;
        QString name;
    };

    /** The gamepad on the right; empty: none is connected. */
    QString gamepad() const;
    /** Then those of addTab(). */
    enum Tab { BUTTONS, SHORTCUTS, PLAYERS };
    void addTabButton(const QString& name, int number);
    void showTab(int chosen);
    void showRows();
    void say(const QString& text);
    void showCodes();
    void showPicture();
    void addPlace(const ControlRow& row, bool keyboard, QWidget* parent, int line);
    void wait(const Place& place, bool add);
    void choose(int code);
    void empty(const Place& place);
    void store(bool keyboard);
    QString nameOf(Action action, bool keyboard) const;
    Bindings& bindings(bool keyboard) { return keyboard ? keys : buttons; }

    Settings& settings;
    Bindings keys, buttons;
    std::vector<Controls::Gamepad> connected;
    std::optional<Wait> waiting;
    QComboBox* systems;
    QComboBox* devices;
    QPushButton *resetKeyboard, *resetGamepad;
    QWidget* names;
    QStackedWidget* pages;
    QHBoxLayout* tabs;
    QButtonGroup* group;
    std::vector<QWidget*> others;
    int tab = BUTTONS;
    GamepadPicture* picture;
    QScrollArea* list;
    QLabel* message;
    std::vector<Place> places;
    /** The gamepad button that each part of the list is about. */
    QHash<const QObject*, Action> about;
};

} // namespace app
