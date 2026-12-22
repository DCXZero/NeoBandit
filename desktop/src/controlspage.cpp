// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "controlspage.h"

#include <QApplication>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>

#include "keys.h"

namespace app {

namespace {

struct Section {
    const char* title;
    std::vector<Action> actions;
};

const std::vector<Section>& sections() {
    static const std::vector<Section> all = {
        {"Buttons", {Action::A, Action::B, Action::X, Action::Y, Action::L, Action::R, Action::L2, Action::R2, Action::L3, Action::R3, Action::Start, Action::Select}},
        {"Buttons on PlayStation and PSP", {Action::Cross, Action::Circle, Action::Square, Action::Triangle}},
        {"D-pad", {Action::Up, Action::Down, Action::Left, Action::Right}},
        {"Left stick", {Action::LeftStickUp, Action::LeftStickDown, Action::LeftStickLeft, Action::LeftStickRight}},
        {"Right stick", {Action::RightStickUp, Action::RightStickDown, Action::RightStickLeft, Action::RightStickRight}},
        {"App", {Action::Menu, Action::FastForward, Action::FastForwardToggle, Action::Turbo, Action::Pause, Action::SaveState, Action::LoadState, Action::NextSlot, Action::Cheats, Action::NextFilter,
                 Action::ShowFps, Action::NextDisc, Action::Reset, Action::FullScreen}},
    };
    return all;
}

/** Said when a key is taken from another action: "Up" alone could be three things. */
QString fullName(Action action) {
    const auto name = QString(actionName(action));
    if (action >= Action::Up && action <= Action::Right) return "D-pad " + name.toLower();
    if (action >= Action::LeftStickLeft && action <= Action::LeftStickDown) return "Left stick " + name.toLower();
    if (action >= Action::RightStickLeft && action <= Action::RightStickDown) return "Right stick " + name.toLower();
    return name;
}

QString codeName(bool keyboard, int code) { return QString::fromStdString(keyboard ? keyName(code) : gamepadCodeName(code)); }

} // namespace

QString keysHelp(const Bindings& keys) {
    QString text;
    auto namesOf = [&](Action action) {
        QStringList names;
        for (const int code : keys.of(action)) names << codeName(true, code).toHtmlEscaped();
        return names.isEmpty() ? QString("-") : names.join(" / ");
    };
    text += "<table cellspacing=\"0\" cellpadding=\"2\">";
    auto row = [&](const QString& what, const QString& how) {
        text += "<tr><td>" + what + "&nbsp;&nbsp;&nbsp;&nbsp;</td><td><b>" + how + "</b></td></tr>";
    };
    for (const auto& section : sections()) {
        const bool cross = section.actions.front() != Action::Cross && section.actions.size() == 4;
        if (cross) {
            QStringList all;
            for (const auto action : section.actions) all << namesOf(action);
            row(section.title, all.join(", "));
        } else {
            for (const auto action : section.actions) row(actionName(action), namesOf(action));
        }
    }
    row("Leave full screen", "Escape");
    row("Touch screen", "Mouse");
    return text + "</table><p>On consoles without a stick, the left stick's keys move the d-pad.<br>"
                  "DOS games get every key except the full screen one: hold Ctrl for the app's.<br>"
                  "Change them in File &gt; Settings &gt; Controls.</p>";
}

ControlsPage::ControlsPage(Settings& settings, const std::vector<Controls::Gamepad>& gamepads, QWidget* parent)
        : QWidget(parent), settings(settings) {
    devices = new QComboBox;
    connect(devices, &QComboBox::currentIndexChanged, this, &ControlsPage::showDevice);
    auto* reset = new QPushButton("Back to defaults");
    connect(reset, &QPushButton::clicked, this, [this] {
        cancel();
        bindings = device().isEmpty() ? defaultKeys() : defaultButtons();
        store();
        message->setText("These are the default controls.");
    });
    auto* top = new QHBoxLayout;
    top->addWidget(devices, 1);
    top->addWidget(reset);

    playerRow = new QWidget;
    auto* player = new QComboBox;
    for (int i = 1; i <= Controls::PLAYERS; i++) player->addItem(QString("Player %1").arg(i));
    player->setCurrentIndex(settings.keyboardPlayer());
    connect(player, &QComboBox::activated, this, [this](int index) {
        this->settings.setKeyboardPlayer(index);
        emit changed();
    });
    auto* playerLayout = new QHBoxLayout(playerRow);
    playerLayout->setContentsMargins(0, 0, 0, 0);
    playerLayout->addWidget(new QLabel("The keyboard plays as"));
    playerLayout->addWidget(player);
    playerLayout->addStretch();

    auto* table = new QWidget;
    auto* grid = new QGridLayout(table);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(2, 1);
    places.resize(size_t(ACTIONS) * Bindings::MOST);
    removers.resize(size_t(ACTIONS));
    int row = 0;
    for (const auto& section : sections()) {
        const bool keyboardOnly = section.actions.front() == Action::Cross;
        const auto put = [&](QWidget* widget, int column, int columns = 1) {
            grid->addWidget(widget, row, column, 1, columns);
            if (keyboardOnly) onlyKeyboard.push_back(widget);
        };
        put(new QLabel(QString("<b>%1</b>").arg(section.title)), 0, 4);
        row++;
        for (const auto action : section.actions) {
            put(new QLabel(actionName(action)), 0);
            for (size_t i = 0; i < Bindings::MOST; i++) {
                auto* place = new QPushButton;
                place->setObjectName(QString("%1-%2").arg(actionId(action)).arg(i));
                place->setAccessibleName(fullName(action));
                // Enter in the dialog isn't for them.
                place->setAutoDefault(false);
                connect(place, &QPushButton::clicked, this, [this, action, i] { wait(action, i); });
                put(place, int(i) + 1);
                places[size_t(action) * Bindings::MOST + i] = place;
            }
            auto* remove = new QPushButton("\u2715");
            remove->setAutoDefault(false);
            remove->setFixedWidth(30);
            remove->setObjectName("narrow");
            remove->setToolTip("Leave it with none");
            remove->setAccessibleName("Leave " + fullName(action) + " with none");
            connect(remove, &QPushButton::clicked, this, [this, action] {
                cancel();
                bindings.codes[size_t(action)].clear();
                store();
            });
            put(remove, 3);
            removers[size_t(action)] = remove;
            row++;
        }
    }
    list = new QScrollArea;
    list->setWidgetResizable(true);
    list->setFrameShape(QFrame::NoFrame);
    list->setWidget(table);

    message = new QLabel;
    message->setObjectName("controlsMessage");
    message->setWordWrap(true);
    message->setMinimumHeight(message->fontMetrics().lineSpacing() * 2);

    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addWidget(playerRow);
    layout->addWidget(list, 1);
    layout->addWidget(message);
    setGamepads(gamepads);
    qApp->installEventFilter(this);
}

ControlsPage::~ControlsPage() { qApp->removeEventFilter(this); }

QString ControlsPage::device() const { return devices->currentData().toString(); }

void ControlsPage::setGamepads(const std::vector<Controls::Gamepad>& gamepads) {
    const auto before = device();
    {
        const QSignalBlocker quiet(devices);
        devices->clear();
        devices->addItem("Keyboard", QString());
        for (const auto& gamepad : gamepads) {
            const auto id = QString::fromStdString(gamepad.id);
            const auto name = QString::fromStdString(gamepad.name);
            // Two of the same kind have the same controls.
            if (const int known = devices->findData(id); known > 0) {
                devices->setItemText(known, devices->itemText(known).chopped(1) + QString(", %1)").arg(gamepad.player + 1));
            } else {
                devices->addItem(QString("%1 (player %2)").arg(name).arg(gamepad.player + 1), id);
            }
        }
        devices->setCurrentIndex(std::max(0, devices->findData(before)));
    }
    if (places.empty()) return;
    // A gamepad that comes or goes doesn't disturb what's being done with another.
    if (device() != before || bindings == Bindings {}) showDevice();
}

void ControlsPage::showDevice() {
    cancel();
    const auto id = device();
    bindings = id.isEmpty() ? settings.keyboard() : settings.gamepad(id);
    playerRow->setVisible(id.isEmpty());
    for (auto* widget : onlyKeyboard) widget->setVisible(id.isEmpty());
    message->setText(id.isEmpty() ? "Click a button, then press the key for it. On consoles without a stick, the left stick's keys move the d-pad."
                                  : "Click a button, then press the gamepad's button for it, or move its stick. Other gamepads of this kind get the same controls.");
    showCodes();
}

void ControlsPage::showCodes() {
    const bool keyboard = device().isEmpty();
    for (int action = 0; action < ACTIONS; action++) {
        const auto& codes = bindings.of(Action(action));
        for (size_t i = 0; i < Bindings::MOST; i++) {
            const bool now = waiting && *waiting == std::pair(Action(action), i);
            auto* place = places[size_t(action) * Bindings::MOST + i];
            // A single "&" would underline the next letter.
            place->setText(now ? QString("Press...") : i < codes.size() ? codeName(keyboard, codes[i]).replace('&', "&&") : QString());
            place->setEnabled(i <= codes.size());
            place->setDown(now);
        }
        removers[size_t(action)]->setEnabled(!codes.empty());
    }
}

void ControlsPage::wait(Action action, size_t index) {
    cancel();
    waiting = std::pair(action, index);
    showCodes();
    message->setText(device().isEmpty() ? "Press the key for " + fullName(action) + ", or Escape to leave it as it was."
                                        : "Press the gamepad's button for " + fullName(action) + ", or Escape on the keyboard to leave it as it was.");
    if (!device().isEmpty()) emit listen(device());
}

void ControlsPage::cancel() {
    if (!waiting) return;
    waiting.reset();
    message->clear();
    showCodes();
    emit listen({});
}

void ControlsPage::choose(int code) {
    const auto [action, index] = *waiting;
    const auto* loser = bindings.set(action, index, code);
    cancel();
    store();
    const auto name = codeName(device().isEmpty(), code);
    message->setText(loser != nullptr ? QString("%1 is now %2, and no longer %3.").arg(name, fullName(action), fullName(*loser))
                                      : QString("%1 is now %2.").arg(name, fullName(action)));
}

void ControlsPage::store() {
    if (const auto id = device(); id.isEmpty()) settings.setKeyboard(bindings);
    else settings.setGamepad(id, bindings);
    showCodes();
    emit changed();
}

void ControlsPage::gamepadPressed(int code) {
    if (waiting && !device().isEmpty()) choose(code);
}

bool ControlsPage::eventFilter(QObject* object, QEvent* event) {
    if (!waiting) return QWidget::eventFilter(object, event);
    if (event->type() == QEvent::MouseButtonPress && object->isWidgetType() && window()->isAncestorOf(static_cast<QWidget*>(object))) {
        // Clicked somewhere else; the click still does what it does.
        cancel();
        return false;
    }
    if (event->type() == QEvent::ShortcutOverride) {
        event->accept();
        return true;
    }
    if (event->type() == QEvent::KeyRelease) return true;
    if (event->type() != QEvent::KeyPress) return QWidget::eventFilter(object, event);
    const auto& key = *static_cast<QKeyEvent*>(event);
    if (key.isAutoRepeat()) return true;
    if (key.key() == Qt::Key_Escape) {
        cancel();
    } else if (device().isEmpty()) {
        const auto place = toSdl(key, true).key.scancode;
        if (place == SDL_SCANCODE_UNKNOWN) message->setText("This key can't be used. Press another, or Escape.");
        else if (place == SDL_SCANCODE_LCTRL || place == SDL_SCANCODE_RCTRL || place == SDL_SCANCODE_LALT || place == SDL_SCANCODE_RALT)
            message->setText("Ctrl and Alt are for the menus. Press another key, or Escape.");
        else choose(place);
    }
    return true;
}

void ControlsPage::hideEvent(QHideEvent* event) {
    cancel();
    QWidget::hideEvent(event);
}

} // namespace app
