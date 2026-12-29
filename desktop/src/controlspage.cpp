// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "controlspage.h"

#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>

#include "card.h"
#include "gamepadpicture.h"
#include "input/keypad.h"
#include "keys.h"
#include "messages.h"
#include "settingdata.h"
#include "texts.h"
#include "touch/layout.h"
#include "translate.h"

namespace catalog = lemuroid::catalog;
namespace touch = lemuroid::touch;

namespace app {

namespace {

using Row = ControlRow;
using Section = ControlSection;

constexpr int PICTURE = 28;

Row same(Action action) { return {actionName(action), action, action}; }

std::vector<Row> same(std::initializer_list<Action> actions) {
    std::vector<Row> rows;
    for (const auto action : actions) rows.push_back(same(action));
    return rows;
}

QString sonyName(Action action) {
    const auto named = [](const char* sign, const char* name) { return QString::fromUtf8(sign) + "  " + tl(name); };
    switch (action) {
        case Action::Cross: return named("\u2715", later("Cross"));
        case Action::Circle: return named("\u25CB", later("Circle"));
        case Action::Square: return named("\u25A1", later("Square"));
        default: return named("\u25B3", later("Triangle"));
    }
}

QString buttonName(const touch::ButtonName& button) {
    switch (button.icon) {
        case touch::Icon::Cross: return sonyName(Action::Cross);
        case touch::Icon::Circle: return sonyName(Action::Circle);
        case touch::Icon::Square: return sonyName(Action::Square);
        case touch::Icon::Triangle: return sonyName(Action::Triangle);
        case touch::Icon::Coin: return tl("Insert coin");
        case touch::Icon::Start: return "Start";
        case touch::Icon::Select: return "Select";
        case touch::Icon::Microphone: return tl("Microphone");
        case touch::Icon::CloseScreen: return tl("Close the console");
        default: return button.label.empty() ? tl("Button") : QString::fromStdString(button.label);
    }
}

} // namespace

std::vector<ControlSection> buttonSections(const catalog::GameSystem* system) {
    touch::ControllerButtons has;
    if (system != nullptr) {
        const auto& ports = system->cores.front().controllers;
        // Of its controllers, the one with the most: the user can choose it, or the game.
        if (!ports.empty()) for (const auto& kind : ports.front().configs) {
            const auto its = touch::buttonsOf(kind.touchControllerId);
            const auto size = [](const auto& one) { return one.buttons.size() + (one.leftStick ? 1 : 0) + (one.rightStick ? 1 : 0); };
            if (size(its) > size(has)) has = its;
        }
        // Those that are keys of its number keypad.
        for (const auto& key : lemuroid::input::keypadFor(system->cores.front().coreId)) {
            if (key.kind != lemuroid::input::KeypadKey::Kind::Button) continue;
            if (std::ranges::find(has.buttons, key.code, &touch::ButtonName::id) == has.buttons.end()) has.buttons.push_back({key.code, key.label});
        }
    } else {
        has.leftStick = has.rightStick = true;
    }
    const auto keySet = system != nullptr ? keySetOf(system->id) : KeySet::Common;
    std::vector<Section> all;
    Section buttons {tl("Buttons"), {}};
    for (const auto action : {Action::A, Action::B, Action::X, Action::Y, Action::L, Action::R, Action::L2, Action::R2, Action::L3, Action::R3, Action::Select, Action::Start}) {
        const auto button = std::ranges::find(has.buttons, int(action), &touch::ButtonName::id);
        const auto key = keyedAs(action, keySet);
        // An arcade machine's six have its names, also the two that only some games have.
        if (isArcade(key)) {
            buttons.rows.push_back({arcadeName(key), key, action});
            continue;
        }
        const bool used = system == nullptr || button != has.buttons.end();
        buttons.rows.push_back({used && system != nullptr ? buttonName(*button) : actionName(action), key, action, used});
    }
    all.push_back(std::move(buttons));
    all.push_back({tl("D-pad"), same({Action::Up, Action::Down, Action::Left, Action::Right})});
    all.push_back({has.leftStick ? tl("Left stick") : tl("Left stick, which moves the d-pad here"), same({Action::LeftStickUp, Action::LeftStickDown, Action::LeftStickLeft, Action::LeftStickRight})});
    all.push_back({has.cButtons ? tl("C buttons") : tl("Right stick"), same({Action::RightStickUp, Action::RightStickDown, Action::RightStickLeft, Action::RightStickRight})});
    for (auto& row : all.back().rows) row.used = has.rightStick;
    if (system == nullptr) {
        Section own {tl("Keys on PlayStation and PSP"), {}};
        // Gamepads have them in the same places.
        for (const auto action : {Action::Circle, Action::Cross, Action::Triangle, Action::Square}) own.rows.push_back({sonyName(action), action, {}});
        all.push_back(std::move(own));
        Section n64 {tl("Keys on Nintendo 64"), {}};
        for (const auto action : {Action::N64A, Action::N64B, Action::N64Z}) n64.rows.push_back({actionName(action), action, {}});
        all.push_back(std::move(n64));
        Section arcade {tl("Keys on arcade games"), {}};
        for (const auto action : {Action::ArcadeA, Action::ArcadeB, Action::ArcadeC, Action::ArcadeD, Action::ArcadeE, Action::ArcadeF}) arcade.rows.push_back({actionName(action), action, {}});
        all.push_back(std::move(arcade));
    }
    return all;
}

std::vector<ControlSection> shortcutSections() {
    return {
        {tl("Game"), same({Action::Menu, Action::Pause, Action::FastForward, Action::FastForwardToggle, Action::Turbo, Action::Cheats, Action::NextDisc})},
        {tl("Save states"), same({Action::SaveState, Action::LoadState, Action::NextSlot})},
        {tl("Picture and sound"), same({Action::FullScreen, Action::NextFilter, Action::ShowFps, Action::Screenshot, Action::Mute})},
    };
}

QString fullName(Action action, const QString& name) {
    if (action >= Action::Up && action <= Action::Right) return tl(std::array {later("D-pad up"), later("D-pad down"), later("D-pad left"), later("D-pad right")}[size_t(action) - size_t(Action::Up)]);
    if (action >= Action::LeftStickLeft && action <= Action::LeftStickDown) return tl(std::array {later("Left stick left"), later("Left stick right"), later("Left stick up"), later("Left stick down")}[size_t(action) - size_t(Action::LeftStickLeft)]);
    if (action >= Action::RightStickLeft && action <= Action::RightStickDown) return tl(std::array {later("Right stick left"), later("Right stick right"), later("Right stick up"), later("Right stick down")}[size_t(action) - size_t(Action::RightStickLeft)]);
    // Without the symbol: its name says it.
    auto simple = name.simplified();
    for (const auto symbol : {u'\u2715', u'\u25CB', u'\u25A1', u'\u25B3'}) if (simple.startsWith(symbol)) return simple.mid(1).trimmed();
    return simple;
}

QString codeName(bool keyboard, int code) { return QString::fromStdString(keyboard ? keyName(code) : gamepadCodeName(code)); }

QString buttonPictureName(int code) {
    static const QHash<int, QString> names = {
        {SDL_GAMEPAD_BUTTON_SOUTH, "south"}, {SDL_GAMEPAD_BUTTON_EAST, "east"}, {SDL_GAMEPAD_BUTTON_WEST, "west"}, {SDL_GAMEPAD_BUTTON_NORTH, "north"},
        {SDL_GAMEPAD_BUTTON_BACK, "back"}, {SDL_GAMEPAD_BUTTON_GUIDE, "guide"}, {SDL_GAMEPAD_BUTTON_START, "start"}, {SDL_GAMEPAD_BUTTON_TOUCHPAD, "touchpad"},
        {SDL_GAMEPAD_BUTTON_LEFT_STICK, "left_stick_press"}, {SDL_GAMEPAD_BUTTON_RIGHT_STICK, "right_stick_press"},
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, "left_shoulder"}, {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, "right_shoulder"},
        {SDL_GAMEPAD_BUTTON_DPAD_UP, "dpad_up"}, {SDL_GAMEPAD_BUTTON_DPAD_DOWN, "dpad_down"}, {SDL_GAMEPAD_BUTTON_DPAD_LEFT, "dpad_left"}, {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, "dpad_right"},
        {axisCode(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, true), "left_trigger"}, {axisCode(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, true), "right_trigger"},
        {axisCode(SDL_GAMEPAD_AXIS_LEFTX, false), "left_stick_left"}, {axisCode(SDL_GAMEPAD_AXIS_LEFTX, true), "left_stick_right"},
        {axisCode(SDL_GAMEPAD_AXIS_LEFTY, false), "left_stick_up"}, {axisCode(SDL_GAMEPAD_AXIS_LEFTY, true), "left_stick_down"},
        {axisCode(SDL_GAMEPAD_AXIS_RIGHTX, false), "right_stick_left"}, {axisCode(SDL_GAMEPAD_AXIS_RIGHTX, true), "right_stick_right"},
        {axisCode(SDL_GAMEPAD_AXIS_RIGHTY, false), "right_stick_up"}, {axisCode(SDL_GAMEPAD_AXIS_RIGHTY, true), "right_stick_down"},
    };
    return names.value(code);
}

QImage buttonPicture(const QString& file, QRgb color) {
    QImage image(file);
    if (image.isNull()) return image;
    image = image.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < image.height(); y++) {
        auto* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < image.width(); x++) {
            const auto pixel = line[x];
            if (std::min({qRed(pixel), qGreen(pixel), qBlue(pixel)}) > 225) line[x] = qRgba(qRed(color), qGreen(color), qBlue(color), qAlpha(pixel));
        }
    }
    return image;
}

namespace {

// Pictures

/** Four circles, and the one in the button's place on a gamepad filled. */
QPixmap placePicture(int filled, const QPalette& palette, double ratio) {
    QPixmap picture(QSize(PICTURE, PICTURE) * ratio);
    picture.setDevicePixelRatio(ratio);
    picture.fill(Qt::transparent);
    QPainter painter(&picture);
    painter.setRenderHint(QPainter::Antialiasing);
    constexpr double MIDDLE = PICTURE / 2.0, FAR = 8.6, RADIUS = 3.4;
    // Bottom, left, right, top.
    const QPointF places[] = {{MIDDLE, MIDDLE + FAR}, {MIDDLE - FAR, MIDDLE}, {MIDDLE + FAR, MIDDLE}, {MIDDLE, MIDDLE - FAR}};
    for (int i = 0; i < 4; i++) {
        const auto color = palette.color(i == filled ? QPalette::Text : QPalette::PlaceholderText);
        painter.setPen(QPen(color, 1.3));
        painter.setBrush(i == filled ? QBrush(color) : Qt::NoBrush);
        painter.drawEllipse(places[i], RADIUS, RADIUS);
    }
    return picture;
}

QPixmap symbolPicture(const QString& label, const QPalette& palette, double ratio) {
    constexpr int SIZE = 18;
    QPixmap picture(QSize(SIZE, SIZE) * ratio);
    picture.setDevicePixelRatio(ratio);
    picture.fill(Qt::transparent);
    QPainter painter(&picture);
    painter.setRenderHint(QPainter::Antialiasing);
    return drawSymbol(painter, label, {SIZE / 2.0, SIZE / 2.0}, 6.2, palette.color(QPalette::Text)) ? picture : QPixmap();
}

/** The gamepad's button for those of the PlayStation and Nintendo 64, which have keys of their own. */
Action onGamepad(Action action) {
    switch (action) {
        case Action::Cross: return Action::B;
        case Action::Circle: return Action::A;
        case Action::Square: return Action::Y;
        case Action::Triangle: return Action::X;
        case Action::N64A: return Action::B;
        case Action::N64B: return Action::Y;
        case Action::N64Z: return Action::L2;
        case Action::ArcadeA: return Action::B;
        case Action::ArcadeB: return Action::A;
        case Action::ArcadeC: return Action::Y;
        case Action::ArcadeD: return Action::X;
        case Action::ArcadeE: return Action::R;
        case Action::ArcadeF: return Action::L;
        default: return action;
    }
}

/** On an Xbox gamepad's place for it: bottom, left, right, top; -1: it isn't one of the four. */
int placeOnGamepad(Action action) {
    switch (action) {
        case Action::B: case Action::Cross: case Action::N64A: case Action::ArcadeA: return 0;
        case Action::Y: case Action::Square: case Action::N64B: case Action::ArcadeC: return 1;
        case Action::A: case Action::Circle: case Action::ArcadeB: return 2;
        case Action::X: case Action::Triangle: case Action::ArcadeD: return 3;
        default: return -1;
    }
}

QString pictureFile(int code, const std::string& style) {
    const auto name = buttonPictureName(code);
    if (name.isEmpty()) return {};
    return QString(":/buttons/%1/%2.png").arg(QString::fromStdString(style), name);
}

/** The keys, or the gamepad's buttons, one next to another. */
QPixmap codesPicture(const std::vector<int>& codes, bool keyboard, const std::string& style, const QFont& given, const QPalette& palette, double ratio) {
    auto font = given;
    font.setBold(true);
    const QFontMetrics metrics(font);
    struct Part {
        QImage image;
        QString text;
        int width;
    };
    std::vector<Part> parts;
    int width = 0;
    const auto color = palette.color(QPalette::Text);
    for (const int code : codes) {
        Part part {keyboard ? QImage() : buttonPicture(pictureFile(code, style), color.rgb()), {}, PICTURE};
        if (part.image.isNull()) {
            part.text = !keyboard && code == SDL_GAMEPAD_BUTTON_GUIDE && style == "playstation" ? QString("PS") : codeName(keyboard, code);
            part.width = std::max(PICTURE - 4, metrics.horizontalAdvance(part.text) + 10);
        }
        width += part.width + (parts.empty() ? 0 : 6);
        parts.push_back(std::move(part));
    }
    QPixmap picture(QSize(std::max(1, width), PICTURE) * ratio);
    picture.setDevicePixelRatio(ratio);
    picture.fill(Qt::transparent);
    QPainter painter(&picture);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    painter.setFont(font);
    int x = 0;
    for (const auto& part : parts) {
        const QRect place(x, 0, part.width, PICTURE);
        if (!part.image.isNull()) {
            painter.drawImage(place, part.image);
        } else {
            painter.setPen(Qt::NoPen);
            painter.setBrush(color);
            painter.drawRoundedRect(place.adjusted(0, 2, 0, -2), 5, 5);
            painter.setPen(palette.color(QPalette::Base));
            painter.drawText(place, Qt::AlignCenter, part.text);
        }
        x += part.width + 6;
    }
    return picture;
}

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
    auto sections = buttonSections(nullptr);
    for (auto& section : shortcutSections()) sections.push_back(std::move(section));
    for (const auto& section : sections) {
        const auto first = *section.rows.front().key;
        if (first == Action::Up || first == Action::LeftStickUp || first == Action::RightStickUp) {
            QStringList all;
            for (const auto& line : section.rows) all << namesOf(*line.key);
            row(section.title, all.join(", "));
        } else {
            for (const auto& line : section.rows) row(withSymbols(line.name.simplified().toHtmlEscaped(), QApplication::font(), QApplication::palette().color(QPalette::Text)), namesOf(*line.key));
        }
    }
    row(tl("Touch screen"), tl("Mouse"));
    return text + "</table><p>" + tl("On consoles without a stick, the left stick's keys move the d-pad.") + "<br>" +
           tl("DOS games get every key except the full screen one: hold Ctrl for the app's (Ctrl+F1 for the menu).") + "<br>" +
           tl("Change them in Tools > Settings > Controls.").toHtmlEscaped() + "</p>";
}

ControlsPage::ControlsPage(Settings& settings, const std::vector<Controls::Gamepad>& gamepads, const catalog::GameSystem* system, QWidget* parent)
        : QWidget(parent), settings(settings), keys(settings.keyboard()), buttons(defaultButtons()) {
    systems = new ChoiceBox;
    systems->addItem(tl("Any console"), QString());
    for (const auto& maker : systemsByMaker()) {
        for (const auto* each : maker.systems) {
            systems->addItem(QIcon(":/systems/" + systemGroup(*each) + ".png"), systemName(*each), QString::fromStdString(each->id));
        }
    }
    if (system != nullptr) systems->setCurrentIndex(std::max(0, systems->findData(QString::fromStdString(system->id))));
    connect(systems, &QComboBox::currentIndexChanged, this, &ControlsPage::showRows);
    names = new QWidget;
    auto* top = new QHBoxLayout(names);
    top->setContentsMargins(0, 0, 0, 0);
    top->addWidget(new QLabel(tl("Names as on")));
    top->addWidget(systems, 1);
    auto* icons = new ChoiceBox;
    for (const auto& [id, name] : buttonIcons()) icons->addItem(name, id);
    icons->setCurrentIndex(std::max(0, icons->findData(settings.buttonIcons())));
    connect(icons, &QComboBox::activated, this, [this, icons] {
        this->settings.setButtonIcons(icons->currentData().toString());
        showCodes();
        emit changed();
    });
    top->addSpacing(12);
    top->addWidget(new QLabel(tl("Button icons")));
    top->addWidget(icons, 1);

    devices = new ChoiceBox;
    devices->setAccessibleName(tl("Gamepad"));
    connect(devices, &QComboBox::currentIndexChanged, this, [this] {
        cancel();
        buttons = gamepad().isEmpty() ? defaultButtons() : this->settings.gamepad(gamepad());
        showCodes();
        if (isVisible()) emit watch(gamepad());
    });
    devices->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    devices->setMinimumContentsLength(10);
    auto* keyboardTitle = new QLabel(tl("Keyboard"));
    keyboardTitle->setAlignment(Qt::AlignCenter);
    auto* heads = new QHBoxLayout;
    heads->addStretch(4);
    heads->addWidget(keyboardTitle, 5);
    heads->addWidget(devices, 5);
    // The list's scroll bar.
    heads->setContentsMargins(0, 0, 14, 0);

    picture = new GamepadPicture;
    list = new QScrollArea;
    list->setWidgetResizable(true);
    list->setFrameShape(QFrame::NoFrame);
    message = new QLabel;
    message->setObjectName("controlsMessage");
    message->setWordWrap(true);
    message->setTextFormat(Qt::RichText);
    message->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    // The picture stays where it is, however long the message.
    message->setFixedHeight(8 * message->fontMetrics().lineSpacing());
    const auto reset = [this](const QString& name, bool keyboard) {
        auto* button = new QPushButton(name + "...");
        button->setAutoDefault(false);
        connect(button, &QPushButton::clicked, this, [this, name, keyboard] {
            cancel();
            if (!confirm(this, name, keyboard ? tl("Set every key back to its default, the shortcuts' too?")
                                              : tl("Set every button of %1 back to its default, the shortcuts' too?").arg(devices->currentText()), tl("Reset"))) return;
            bindings(keyboard) = keyboard ? defaultKeys() : defaultButtons();
            store(keyboard);
            say(keyboard ? tl("The keyboard has its default keys again.") : tl("The gamepad has its default buttons again."));
        });
        return button;
    };
    tabs = new QHBoxLayout;
    group = new QButtonGroup(this);
    for (const auto& [name, each] : {std::pair(tl("Buttons"), BUTTONS), std::pair(tl("Shortcuts"), SHORTCUTS), std::pair(tl("Players"), PLAYERS)}) addTabButton(name, each);
    tabs->addStretch();
    resetKeyboard = reset(tl("Reset keyboard"), true);
    resetGamepad = reset(tl("Reset gamepad"), false);
    tabs->addWidget(resetKeyboard);
    tabs->addWidget(resetGamepad);

    auto* left = new QVBoxLayout;
    left->addWidget(names);
    left->addLayout(heads);
    left->addWidget(list, 1);
    auto* right = new QVBoxLayout;
    right->addStretch(3);
    right->addWidget(picture);
    right->addSpacing(12);
    right->addWidget(message);
    right->addStretch(1);
    auto* editor = new QWidget;
    auto* sides = new QHBoxLayout(editor);
    sides->setContentsMargins(0, 0, 0, 0);
    sides->addLayout(left, 1);
    sides->addSpacing(12);
    sides->addLayout(right);
    pages = new QStackedWidget;
    pages->addWidget(editor);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(tabs);
    layout->addSpacing(6);
    layout->addWidget(pages, 1);
    setGamepads(gamepads);
    showTab(BUTTONS);
    qApp->installEventFilter(this);
}

ControlsPage::~ControlsPage() { qApp->removeEventFilter(this); }

QString ControlsPage::gamepad() const { return devices->currentData().toString(); }

void ControlsPage::setGamepads(const std::vector<Controls::Gamepad>& gamepads) {
    const auto before = gamepad();
    connected = gamepads;
    {
        const QSignalBlocker quiet(devices);
        devices->clear();
        for (const auto& pad : gamepads) {
            const auto id = QString::fromStdString(pad.id);
            // Two of the same kind have the same controls.
            if (devices->findData(id) >= 0) continue;
            QStringList players;
            for (const auto& other : gamepads) if (other.id == pad.id && other.player != Controls::NOBODY) players << QString::number(other.player + 1);
            devices->addItem(QString("%1 (%2)").arg(QString::fromStdString(pad.name), players.isEmpty() ? tl("not used") : tl("player %1").arg(players.join(", "))), id);
        }
        if (devices->count() == 0) devices->addItem(tl("No gamepad connected"), QString());
        devices->setCurrentIndex(std::max(0, devices->findData(before)));
        devices->setEnabled(!gamepads.empty());
    }
    // A gamepad that comes or goes doesn't disturb what's being done with another.
    if (gamepad() == before && !gamepads.empty()) return showCodes();
    if (waiting && !waiting->keyboard) cancel();
    buttons = gamepad().isEmpty() ? defaultButtons() : settings.gamepad(gamepad());
    showCodes();
    if (isVisible()) emit watch(gamepad());
}

void ControlsPage::addTabButton(const QString& name, int number) {
    auto* button = new QPushButton(name);
    button->setObjectName("tab");
    button->setCheckable(true);
    button->setChecked(number == BUTTONS);
    button->setAutoDefault(false);
    group->addButton(button);
    connect(button, &QPushButton::clicked, this, [this, number] { showTab(number); });
    tabs->insertWidget(number, button);
}

void ControlsPage::setPlayers(QWidget* page) { pages->insertWidget(1, page); }

void ControlsPage::addTab(const QString& name, QWidget* page) {
    addTabButton(name, PLAYERS + 1 + int(others.size()));
    others.push_back(page);
    pages->addWidget(page);
}

/** Any text: it's not read as HTML. */
void ControlsPage::say(const QString& text) {
    message->setText(withSymbols(text.toHtmlEscaped().replace('\n', "<br>"), message->font(), palette().color(QPalette::Text)));
}

void ControlsPage::showTab(int chosen) {
    cancel();
    tab = chosen;
    names->setVisible(tab == BUTTONS);
    resetKeyboard->setVisible(tab < PLAYERS);
    resetGamepad->setVisible(tab < PLAYERS);
    if (tab > PLAYERS) return pages->setCurrentWidget(others[size_t(tab - PLAYERS - 1)]);
    pages->setCurrentIndex(tab == PLAYERS ? 1 : 0);
    if (tab == PLAYERS) return void(pages->currentWidget()->setFocus());
    showRows();
    const auto how = tl("Click one, then press the key for it. Shift+click adds a second one, right-click leaves it with none.");
    say(tab == BUTTONS ? how + '\n' + tl("Your keys are the same on every console, only the names change. PlayStation and PSP have their own keys for \u2715 \u25CB \u25A1 \u25B3, and Nintendo 64 for A, B and Z.") + ' ' + tl("Arcade games have their own keys for A to F.")
                       : tl("What the app does while you play.") + ' ' + how);
}

void ControlsPage::showRows() {
    cancel();
    places.clear();
    about.clear();
    picture->setShown({});
    auto* table = new QWidget;
    auto* grid = new QGridLayout(table);
    grid->setContentsMargins(0, 0, 4, 0);
    grid->setVerticalSpacing(4);
    grid->setColumnStretch(1, 4);
    grid->setColumnStretch(2, 5);
    grid->setColumnStretch(3, 5);
    int line = 0;
    const auto sections = tab == SHORTCUTS ? shortcutSections() : buttonSections(catalog::findSystemById(systems->currentData().toString().toStdString()));
    for (const auto& section : sections) {
        auto* title = new QLabel(QString("<b>%1</b>").arg(section.title));
        title->setForegroundRole(QPalette::BrightText);
        title->setContentsMargins(0, line == 0 ? 2 : 10, 0, 2);
        grid->addWidget(title, line++, 0, 1, 4);
        for (const auto& row : section.rows) {
            const auto action = row.button ? *row.button : *row.key;
            const int place = placeOnGamepad(action);
            const auto shows = onGamepad(action);
            auto colors = palette();
            if (!row.used) colors.setCurrentColorGroup(QPalette::Disabled);
            if (place >= 0) {
                auto* picture = new QLabel;
                picture->setPixmap(placePicture(place, colors, devicePixelRatioF()));
                grid->addWidget(picture, line, 0);
                about[picture] = shows;
            }
            auto* name = new QWidget;
            auto* parts = new QHBoxLayout(name);
            parts->setContentsMargins(0, 0, 0, 0);
            auto* text = new QLabel(row.name);
            auto font = text->font();
            if (place >= 0) font.setPointSizeF(font.pointSizeF() * 1.15);
            text->setFont(font);
            if (!row.used) {
                name->setEnabled(false);
                name->setToolTip(tl("This console doesn't have it"));
            }
            about[name] = shows;
            if (const auto drawn = symbolPicture(row.name.section(' ', 0, 0), palette(), devicePixelRatioF()); !drawn.isNull()) {
                auto* symbol = new QLabel;
                symbol->setPixmap(drawn);
                parts->addWidget(symbol);
                text->setText(row.name.section(' ', 1).trimmed());
            }
            parts->addWidget(text, 1);
            grid->addWidget(name, line, place >= 0 ? 1 : 0, 1, place >= 0 ? 1 : 2);
            if (row.key) addPlace(row, true, table, line);
            if (row.button) addPlace(row, false, table, line);
            line++;
        }
    }
    const int scrolled = list->verticalScrollBar()->value();
    list->setWidget(table);
    // Another console's names, in the same places.
    list->verticalScrollBar()->setValue(scrolled);
    showCodes();
}

void ControlsPage::addPlace(const Row& row, bool keyboard, QWidget* parent, int line) {
    auto* button = new QPushButton;
    button->setObjectName("code");
    // Enter in the dialog isn't for them.
    button->setAutoDefault(false);
    button->setContextMenuPolicy(Qt::CustomContextMenu);
    button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    const auto action = keyboard ? *row.key : *row.button;
    const Place place {action, keyboard, fullName(action, row.name), button, row.used};
    about[button] = onGamepad(action);
    connect(button, &QPushButton::clicked, this, [this, place] { wait(place, (QApplication::keyboardModifiers() & Qt::ShiftModifier) != 0); });
    connect(button, &QWidget::customContextMenuRequested, this, [this, place] { empty(place); });
    static_cast<QGridLayout*>(parent->layout())->addWidget(button, line, keyboard ? 2 : 3);
    places.push_back(place);
}

void ControlsPage::showCodes() {
    auto style = settings.buttonIcons().toStdString();
    if (style.empty()) style = Controls::Gamepad().style;
    for (const auto& pad : connected) if (QString::fromStdString(pad.id) == gamepad()) style = pad.style;
    resetGamepad->setEnabled(!gamepad().isEmpty());
    for (const auto& place : places) {
        const auto& codes = bindings(place.keyboard).of(place.action);
        const bool now = waiting && waiting->action == place.action && waiting->keyboard == place.keyboard;
        place.button->setText(now ? tl("Press...") : QString());
        place.button->setDown(now);
        place.button->setEnabled(place.used && (place.keyboard || !gamepad().isEmpty()));
        if (now || codes.empty()) {
            place.button->setIcon({});
        } else {
            // The app's colors: in a scrolling page, its own background is transparent.
            const auto picture = codesPicture(codes, place.keyboard, style, font(), QApplication::palette(), devicePixelRatioF());
            place.button->setIcon(picture);
            place.button->setIconSize(picture.deviceIndependentSize().toSize());
        }
        QStringList names;
        for (const int code : codes) names << codeName(place.keyboard, code);
        const auto keys = names.isEmpty() ? text("value_mupen64plus_mupen64plus_pak1_none") : names.join(", ");
        place.button->setToolTip("<span>" + withSymbols(keys.toHtmlEscaped(), QToolTip::font(), palette().color(QPalette::ToolTipText)) + "</span>");
        place.button->setAccessibleName(QString("%1, %2: %3").arg(place.name, place.keyboard ? tl("Keyboard") : tl("Gamepad"), keys));
    }
    showPicture();
}

std::array<QString, 4> faceLabels(const catalog::GameSystem* system, const Bindings& buttons) {
    std::array<QString, 4> labels;
    const auto sections = buttonSections(system);
    for (size_t i = 0; i < labels.size(); i++) {
        const auto* action = buttons.find(int(i));
        if (action == nullptr) continue;
        for (const auto& row : sections.front().rows) if (row.used && row.button == *action) labels[i] = row.name.section(' ', 0, 0);
        // "Insert coin" doesn't fit.
        if (labels[i].size() > 2) labels[i].clear();
    }
    return labels;
}

void ControlsPage::showPicture() {
    picture->setLabels(faceLabels(catalog::findSystemById(systems->currentData().toString().toStdString()), buttons));
    picture->setConnected(!gamepad().isEmpty());
}

void ControlsPage::gamepadState(const Controls::GamepadState& state) { picture->setState(state); }

void ControlsPage::wait(const Place& place, bool add) {
    cancel();
    waiting = Wait {place.action, place.keyboard, add, place.name};
    showCodes();
    say(place.keyboard ? tl("Press the key for %1").arg(place.name) + ". " + tl("Esc leaves it as it was.")
                                    : tl("Press the gamepad's button for %1, or move its stick.").arg(place.name) + ' ' + tl("Esc leaves it as it was."));
    if (!place.keyboard) emit listen(gamepad());
}

void ControlsPage::cancel() {
    if (!waiting) return;
    waiting.reset();
    message->clear();
    showCodes();
    emit listen({});
}

QString ControlsPage::nameOf(Action action, bool keyboard) const {
    for (const auto& place : places) if (place.action == action && place.keyboard == keyboard) return place.name;
    return fullName(action, actionName(action));
}

void ControlsPage::choose(int code) {
    const auto [action, keyboard, add, name] = *waiting;
    auto& all = bindings(keyboard);
    if (!add) all.codes[size_t(action)].clear();
    const auto* loser = all.set(action, Bindings::MOST, code);
    const auto lost = loser != nullptr ? nameOf(*loser, keyboard) : QString();
    cancel();
    store(keyboard);
    const auto pressed = codeName(keyboard, code);
    say(!lost.isEmpty() ? tl("%1 is now %2, and no longer %3").arg(pressed, name, lost) : tl("%1 is now %2").arg(pressed, name));
}

void ControlsPage::empty(const Place& place) {
    cancel();
    if (!place.keyboard && gamepad().isEmpty()) return;
    bindings(place.keyboard).codes[size_t(place.action)].clear();
    store(place.keyboard);
    say(tl(place.keyboard ? "%1 has no key now." : "%1 has no gamepad button now.").arg(place.name));
}

void ControlsPage::store(bool keyboard) {
    if (keyboard) settings.setKeyboard(keys);
    else if (!gamepad().isEmpty()) settings.setGamepad(gamepad(), buttons);
    showCodes();
    emit changed();
}

void ControlsPage::gamepadPressed(int code) {
    if (waiting && !waiting->keyboard) choose(code);
}

bool ControlsPage::eventFilter(QObject* object, QEvent* event) {
    // Where it is on the gamepad, while the mouse is on it.
    if (event->type() == QEvent::Enter || event->type() == QEvent::Leave) {
        if (const auto found = about.constFind(object); found != about.constEnd()) picture->setShown(event->type() == QEvent::Enter ? buttons.of(*found) : std::vector<int>());
    }
    if (!waiting) {
        if (event->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Delete) {
            const auto place = std::ranges::find_if(places, [&](const auto& each) { return each.button == object; });
            if (place != places.end()) {
                empty(*place);
                return true;
            }
        }
        return QWidget::eventFilter(object, event);
    }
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
    } else if (waiting->keyboard) {
        const auto place = toSdl(key, true).key.scancode;
        if (place == SDL_SCANCODE_UNKNOWN) say(tl("This key can't be used. Press another, or Esc."));
        else if (place == SDL_SCANCODE_LCTRL || place == SDL_SCANCODE_RCTRL || place == SDL_SCANCODE_LALT || place == SDL_SCANCODE_RALT)
            say(tl("Ctrl and Alt are for the menus. Press another key, or Esc."));
        else choose(place);
    }
    return true;
}

void ControlsPage::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    emit watch(gamepad());
}

void ControlsPage::hideEvent(QHideEvent* event) {
    cancel();
    emit watch({});
    QWidget::hideEvent(event);
}

} // namespace app
