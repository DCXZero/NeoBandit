// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "controlspage.h"

#include <QApplication>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>

#include "gamepadpicture.h"
#include "keys.h"
#include "messages.h"
#include "texts.h"
#include "touch/layout.h"

namespace catalog = lemuroid::catalog;
namespace touch = lemuroid::touch;

namespace app {

namespace {

using Row = ControlsPage::Row;
using Style = Controls::Gamepad::Style;

constexpr int PICTURE = 28;

struct Section {
    QString title;
    std::vector<Row> rows;
};

Row same(Action action) { return {actionName(action), action, action}; }

std::vector<Row> same(std::initializer_list<Action> actions) {
    std::vector<Row> rows;
    for (const auto action : actions) rows.push_back(same(action));
    return rows;
}

const char* sonyName(Action action) {
    switch (action) {
        case Action::Cross: return "\u2715  Cross";
        case Action::Circle: return "\u25CB  Circle";
        case Action::Square: return "\u25A1  Square";
        default: return "\u25B3  Triangle";
    }
}

QString buttonName(const touch::ButtonName& button) {
    switch (button.icon) {
        case touch::Icon::Cross: return sonyName(Action::Cross);
        case touch::Icon::Circle: return sonyName(Action::Circle);
        case touch::Icon::Square: return sonyName(Action::Square);
        case touch::Icon::Triangle: return sonyName(Action::Triangle);
        case touch::Icon::Coin: return "Insert coin";
        case touch::Icon::Start: return "Start";
        case touch::Icon::Select: return "Select";
        case touch::Icon::Microphone: return "Microphone";
        case touch::Icon::CloseScreen: return "Close the console";
        default: return button.label.empty() ? QString("Button") : QString::fromStdString(button.label);
    }
}

std::vector<Section> sectionsOf(const catalog::GameSystem* system) {
    std::vector<Section> all;
    touch::ControllerButtons has;
    if (system == nullptr) {
        all.push_back({"Buttons", same({Action::A, Action::B, Action::X, Action::Y, Action::L, Action::R, Action::L2, Action::R2, Action::L3, Action::R3,
                                        Action::Select, Action::Start})});
        Section sony {"Buttons on PlayStation and PSP", {}};
        // Gamepads have them in the same places.
        for (const auto action : {Action::Cross, Action::Square, Action::Circle, Action::Triangle}) sony.rows.push_back({sonyName(action), action, {}});
        all.push_back(std::move(sony));
        has.leftStick = has.rightStick = true;
    } else {
        const auto& ports = system->cores.front().controllers;
        if (!ports.empty() && !ports.front().configs.empty()) has = touch::buttonsOf(ports.front().configs.front().touchControllerId);
        Section buttons {"Buttons", {}};
        const bool sony = system->id == "PSX" || system->id == "PSP";
        for (const auto& button : has.buttons) buttons.rows.push_back({buttonName(button), keyedAs(Action(button.id), sony), Action(button.id)});
        all.push_back(std::move(buttons));
    }
    all.push_back({"D-pad", same({Action::Up, Action::Down, Action::Left, Action::Right})});
    all.push_back({has.leftStick ? "Left stick" : "Left stick, which moves the d-pad here", same({Action::LeftStickUp, Action::LeftStickDown, Action::LeftStickLeft, Action::LeftStickRight})});
    if (has.rightStick) all.push_back({has.cButtons ? "C buttons" : "Right stick", same({Action::RightStickUp, Action::RightStickDown, Action::RightStickLeft, Action::RightStickRight})});
    all.push_back({"App", same({Action::Menu, Action::FastForward, Action::FastForwardToggle, Action::Turbo, Action::SaveState, Action::LoadState, Action::NextSlot, Action::Screenshot,
                                Action::NextFilter, Action::ShowFps, Action::Cheats, Action::Mute, Action::FullScreen, Action::Pause, Action::NextDisc})});
    return all;
}

/** Said when a key is taken from another action: "Up" alone could be three things. */
QString fullName(Action action, const QString& name) {
    if (action >= Action::Up && action <= Action::Right) return "D-pad " + name.toLower();
    if (action >= Action::LeftStickLeft && action <= Action::LeftStickDown) return "Left stick " + name.toLower();
    if (action >= Action::RightStickLeft && action <= Action::RightStickDown) return "Right stick " + name.toLower();
    return name.simplified();
}

QString codeName(bool keyboard, int code) { return QString::fromStdString(keyboard ? keyName(code) : gamepadCodeName(code)); }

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

/** On an Xbox gamepad's place for it: bottom, left, right, top; -1: it isn't one of the four. */
int placeOnGamepad(Action action) {
    switch (action) {
        case Action::B: case Action::Cross: return 0;
        case Action::Y: case Action::Square: return 1;
        case Action::A: case Action::Circle: return 2;
        case Action::X: case Action::Triangle: return 3;
        default: return -1;
    }
}

QString pictureFile(int code, Style style) {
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
    const auto name = names.value(code);
    if (name.isEmpty()) return {};
    return QString(":/buttons/%1/%2.png").arg(style == Style::PlayStation ? "playstation" : style == Style::Switch ? "switch" : "xbox", name);
}

/** A gamepad's button; its white parts in the text's colour. Null: there's no picture of it. */
QImage buttonPicture(int code, Style style, QRgb color) {
    QImage image(pictureFile(code, style));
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

/** The keys, or the gamepad's buttons, one next to another. */
QPixmap codesPicture(const std::vector<int>& codes, bool keyboard, Style style, const QFont& given, const QPalette& palette, double ratio) {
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
        Part part {keyboard ? QImage() : buttonPicture(code, style, color.rgb()), {}, PICTURE};
        if (part.image.isNull()) {
            part.text = !keyboard && code == SDL_GAMEPAD_BUTTON_GUIDE && style == Style::PlayStation ? QString("PS") : codeName(keyboard, code);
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
    for (const auto& section : sectionsOf(nullptr)) {
        const auto first = *section.rows.front().key;
        if (first == Action::Up || first == Action::LeftStickUp || first == Action::RightStickUp) {
            QStringList all;
            for (const auto& line : section.rows) all << namesOf(*line.key);
            row(section.title, all.join(", "));
        } else {
            for (const auto& line : section.rows) row(line.name.simplified(), namesOf(*line.key));
        }
    }
    row("Touch screen", "Mouse");
    return text + "</table><p>On consoles without a stick, the left stick's keys move the d-pad.<br>"
                  "DOS games get every key except the full screen one: hold Ctrl for the app's (Ctrl+F1 for the menu).<br>"
                  "Change them in File &gt; Settings &gt; Controls.</p>";
}

ControlsPage::ControlsPage(Settings& settings, const std::vector<Controls::Gamepad>& gamepads, const catalog::GameSystem* system, QWidget* parent)
        : QWidget(parent), settings(settings), keys(settings.keyboard()), buttons(defaultButtons()) {
    systems = new QComboBox;
    systems->addItem("Every button", QString());
    for (const auto& maker : systemsByMaker()) {
        for (const auto* each : maker.systems) {
            systems->addItem(QIcon(":/systems/" + systemGroup(*each) + ".png"), systemName(*each), QString::fromStdString(each->id));
        }
    }
    if (system != nullptr) systems->setCurrentIndex(std::max(0, systems->findData(QString::fromStdString(system->id))));
    connect(systems, &QComboBox::currentIndexChanged, this, &ControlsPage::showSystem);
    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel("Show the buttons of"));
    top->addWidget(systems, 1);

    auto* player = new QComboBox;
    for (int i = 1; i <= Controls::PLAYERS; i++) player->addItem(QString("Keyboard (player %1)").arg(i));
    player->setCurrentIndex(settings.keyboardPlayer());
    player->setAccessibleName("The keyboard plays as");
    connect(player, &QComboBox::activated, this, [this](int index) {
        this->settings.setKeyboardPlayer(index);
        emit changed();
    });
    devices = new QComboBox;
    devices->setAccessibleName("Gamepad");
    connect(devices, &QComboBox::currentIndexChanged, this, [this] {
        cancel();
        buttons = gamepad().isEmpty() ? defaultButtons() : this->settings.gamepad(gamepad());
        showCodes();
        if (isVisible()) emit watch(gamepad());
    });
    for (auto* box : {player, devices}) {
        box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        box->setMinimumContentsLength(10);
    }
    auto* heads = new QHBoxLayout;
    heads->addStretch(4);
    heads->addWidget(player, 5);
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
    message->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    const auto reset = [this](const QString& name, bool keyboard) {
        auto* button = new QPushButton(name + "...");
        button->setAutoDefault(false);
        connect(button, &QPushButton::clicked, this, [this, name, keyboard] {
            cancel();
            if (!confirm(this, name, keyboard ? QString("Set every key back to its default?") : "Set every button of " + devices->currentText() + " back to its default?", "Reset")) return;
            bindings(keyboard) = keyboard ? defaultKeys() : defaultButtons();
            store(keyboard);
            message->setText(keyboard ? "The keyboard has its default keys again." : "The gamepad has its default buttons again.");
        });
        return button;
    };
    auto* bottom = new QHBoxLayout;
    bottom->addWidget(reset("Reset keyboard", true));
    resetGamepad = reset("Reset gamepad", false);
    bottom->addWidget(resetGamepad);
    bottom->addStretch();

    auto* left = new QVBoxLayout;
    left->addLayout(top);
    left->addLayout(heads);
    left->addWidget(list, 1);
    auto* right = new QVBoxLayout;
    right->addWidget(picture);
    right->addSpacing(12);
    right->addWidget(message, 1);
    right->addLayout(bottom);
    auto* layout = new QHBoxLayout(this);
    layout->addLayout(left, 1);
    layout->addSpacing(12);
    layout->addLayout(right);
    message->setText("Click a button, then press the key for it. Shift+click adds a second one, right-click leaves it with none. "
                     "The keys are the same on every console; PlayStation and PSP have their own for \u2715 \u25A1 \u25CB \u25B3.");
    setGamepads(gamepads);
    showSystem();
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
            const auto name = QString::fromStdString(pad.name);
            // Two of the same kind have the same controls.
            if (const int known = devices->findData(id); known >= 0) {
                devices->setItemText(known, devices->itemText(known).chopped(1) + QString(", %1)").arg(pad.player + 1));
            } else {
                devices->addItem(QString("%1 (player %2)").arg(name).arg(pad.player + 1), id);
            }
        }
        if (devices->count() == 0) devices->addItem("No gamepad connected", QString());
        devices->setCurrentIndex(std::max(0, devices->findData(before)));
        devices->setEnabled(!gamepads.empty());
    }
    // A gamepad that comes or goes doesn't disturb what's being done with another.
    if (gamepad() == before && !gamepads.empty()) return;
    if (waiting && !waiting->keyboard) cancel();
    buttons = gamepad().isEmpty() ? defaultButtons() : settings.gamepad(gamepad());
    showCodes();
    if (isVisible()) emit watch(gamepad());
}

void ControlsPage::showSystem() {
    cancel();
    places.clear();
    auto* table = new QWidget;
    auto* grid = new QGridLayout(table);
    grid->setContentsMargins(0, 0, 4, 0);
    grid->setVerticalSpacing(4);
    grid->setColumnStretch(1, 4);
    grid->setColumnStretch(2, 5);
    grid->setColumnStretch(3, 5);
    int line = 0;
    for (const auto& section : sectionsOf(catalog::findSystemById(systems->currentData().toString().toStdString()))) {
        if (section.rows.empty()) continue;
        auto* title = new QLabel(QString("<b>%1</b>").arg(section.title));
        title->setContentsMargins(0, line == 0 ? 2 : 10, 0, 2);
        grid->addWidget(title, line++, 0, 1, 4);
        for (const auto& row : section.rows) {
            const int place = placeOnGamepad(row.button.value_or(*row.key));
            if (place >= 0) {
                auto* picture = new QLabel;
                picture->setPixmap(placePicture(place, palette(), devicePixelRatioF()));
                grid->addWidget(picture, line, 0);
            }
            auto* name = new QWidget;
            auto* parts = new QHBoxLayout(name);
            parts->setContentsMargins(0, 0, 0, 0);
            auto* text = new QLabel(row.name);
            auto font = text->font();
            if (place >= 0) font.setPointSizeF(font.pointSizeF() * 1.15);
            text->setFont(font);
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
    list->setWidget(table);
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
    const Place place {action, keyboard, fullName(action, row.name), button};
    connect(button, &QPushButton::clicked, this, [this, place] { wait(place, (QApplication::keyboardModifiers() & Qt::ShiftModifier) != 0); });
    connect(button, &QWidget::customContextMenuRequested, this, [this, place] { empty(place); });
    static_cast<QGridLayout*>(parent->layout())->addWidget(button, line, keyboard ? 2 : 3);
    places.push_back(place);
}

void ControlsPage::showCodes() {
    auto style = Style::Xbox;
    for (const auto& pad : connected) if (QString::fromStdString(pad.id) == gamepad()) style = pad.style;
    resetGamepad->setEnabled(!gamepad().isEmpty());
    for (const auto& place : places) {
        const auto& codes = bindings(place.keyboard).of(place.action);
        const bool now = waiting && waiting->action == place.action && waiting->keyboard == place.keyboard;
        place.button->setText(now ? "Press..." : QString());
        place.button->setDown(now);
        place.button->setEnabled(place.keyboard || !gamepad().isEmpty());
        if (now || codes.empty()) {
            place.button->setIcon({});
        } else {
            const auto picture = codesPicture(codes, place.keyboard, style, font(), palette(), devicePixelRatioF());
            place.button->setIcon(picture);
            place.button->setIconSize(picture.deviceIndependentSize().toSize());
        }
        QStringList names;
        for (const int code : codes) names << codeName(place.keyboard, code);
        const auto text = names.isEmpty() ? QString("None") : names.join(", ");
        place.button->setToolTip(text);
        place.button->setAccessibleName(QString("%1, %2: %3").arg(place.name, place.keyboard ? "keyboard" : "gamepad", text));
    }
    showPicture();
}

/** Its buttons have the names of what they do on the chosen console. */
void ControlsPage::showPicture() {
    std::array<QString, 4> labels;
    const auto system = systems->currentData().toString().toStdString();
    const auto sections = sectionsOf(catalog::findSystemById(system));
    for (size_t i = 0; i < labels.size(); i++) {
        const auto* action = buttons.find(int(i));
        if (action == nullptr) continue;
        for (const auto& row : sections.front().rows) if (row.button == *action) labels[i] = row.name.section(' ', 0, 0);
        // "Insert coin" doesn't fit.
        if (labels[i].size() > 2) labels[i].clear();
    }
    picture->setLabels(labels);
    picture->setConnected(!gamepad().isEmpty());
}

void ControlsPage::gamepadState(const Controls::GamepadState& state) { picture->setState(state); }

void ControlsPage::wait(const Place& place, bool add) {
    cancel();
    waiting = Wait {place.action, place.keyboard, add, place.name};
    showCodes();
    message->setText(place.keyboard ? "Press the key for " + place.name + ", or Escape to leave it as it was."
                                    : "Press the gamepad's button for " + place.name + ", or move its stick. Escape on the keyboard leaves it as it was.");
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
    message->setText(!lost.isEmpty() ? QString("%1 is now %2, and no longer %3.").arg(pressed, name, lost) : QString("%1 is now %2.").arg(pressed, name));
}

void ControlsPage::empty(const Place& place) {
    cancel();
    if (!place.keyboard && gamepad().isEmpty()) return;
    bindings(place.keyboard).codes[size_t(place.action)].clear();
    store(place.keyboard);
    message->setText(place.name + (place.keyboard ? " has no key now." : " has no gamepad button now."));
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
        if (place == SDL_SCANCODE_UNKNOWN) message->setText("This key can't be used. Press another, or Escape.");
        else if (place == SDL_SCANCODE_LCTRL || place == SDL_SCANCODE_RCTRL || place == SDL_SCANCODE_LALT || place == SDL_SCANCODE_RALT)
            message->setText("Ctrl and Alt are for the menus. Press another key, or Escape.");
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
