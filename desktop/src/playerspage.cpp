// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "playerspage.h"

#include <QComboBox>
#include <QGridLayout>
#include <QLabel>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

#include "card.h"
#include "keyboards.h"
#include "settings.h"
#include "translate.h"

namespace app {

namespace {

#ifdef _WIN32
constexpr bool SEVERAL_KEYBOARDS = true;
#else
constexpr bool SEVERAL_KEYBOARDS = false;
#endif

} // namespace

PlayersPage::PlayersPage(Settings& settings, const Keyboards& keyboards, const std::vector<Controls::Gamepad>& gamepads, QWidget* parent)
        : QWidget(parent), settings(settings), keyboards(keyboards), gamepads(gamepads) {
    // The keys pressed to try a keyboard aren't for a button.
    setFocusPolicy(Qt::StrongFocus);
    auto* card = new Card(tl("Who plays with what"));
    card->note(tl(SEVERAL_KEYBOARDS ? "Press a button on a gamepad, or a key on a keyboard, to see which one it is. Several can be the same player."
                                      : "Press a button on a gamepad to see which one it is. Several can be the same player."));
    auto* holder = new QWidget;
    place = new QVBoxLayout(holder);
    place->setContentsMargins(0, 4, 0, 0);
    card->add(holder);
    card->setMaximumWidth(620);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(card);
    layout->addStretch();
    refresh();
}

void PlayersPage::refresh() {
    delete table;
    rows.clear();
    table = new QWidget;
    auto* grid = new QGridLayout(table);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setColumnStretch(1, 1);
    const auto add = [&](const QString& id, const QString& name, const QString& automatic, std::optional<int> player, const auto& set) {
        const int line = int(rows.size());
        auto* mark = new QLabel;
        mark->setFixedWidth(16);
        auto* title = new QLabel(name);
        title->setTextFormat(Qt::PlainText);
        auto* choice = new QComboBox;
        // A key pressed to try a keyboard doesn't choose.
        choice->setFocusPolicy(Qt::TabFocus);
        choice->setAccessibleName(name);
        choice->setMinimumWidth(190);
        if (!automatic.isEmpty()) choice->addItem(automatic, QVariant());
        for (int i = 0; i < Controls::PLAYERS; i++) choice->addItem(tl("Player %1").arg(i + 1), i);
        choice->addItem(tl("Not used"), Controls::NOBODY);
        choice->setCurrentIndex(!player ? 0 : std::max(0, choice->findData(*player)));
        connect(choice, &QComboBox::activated, this, [this, choice, set] {
            const auto chosen = choice->currentData();
            set(chosen.isValid() ? std::optional(chosen.toInt()) : std::nullopt);
            emit changed();
        });
        grid->addWidget(mark, line, 0);
        grid->addWidget(title, line, 1);
        grid->addWidget(choice, line, 2);
        rows.push_back({id, mark});
    };
    for (const auto& pad : gamepads) {
        const auto id = QString::fromStdString(pad.key);
        const auto own = settings.playerOf(id);
        const auto name = QString::fromStdString(pad.name) + (pad.number > 1 ? QString(" (%1)").arg(pad.number) : QString());
        add(id, name, own ? tl("Automatic") : pad.player < 0 ? tl("Automatic: not used") : tl("Automatic: player %1").arg(pad.player + 1), own,
            [this, id](std::optional<int> player) { settings.setPlayerOf(id, player); });
    }
    // One is just the keyboard.
    const auto& used = keyboards.used();
    const bool several = used.size() > 1 || std::ranges::any_of(used, [&](const auto& each) { return settings.playerOf(KEYBOARD_PLAYER + each.id).has_value(); });
    add(several ? QString("-") : used.empty() ? QString() : used.front().id, several ? tl("Keyboards") : tl("Keyboard"), {}, settings.keyboardPlayer(),
        [this](std::optional<int> player) { settings.setKeyboardPlayer(*player); });
    for (const auto& each : used) {
        if (!several) break;
        const auto id = KEYBOARD_PLAYER + each.id;
        add(each.id, "    " + each.name, tl("As above"), settings.playerOf(id), [this, id](std::optional<int> player) { settings.setPlayerOf(id, player); });
    }
    place->addWidget(table);
    showUsed(last);
}

void PlayersPage::setGamepads(const std::vector<Controls::Gamepad>& now) {
    gamepads = now;
    // Not while one of its lists is still telling what was chosen.
    QTimer::singleShot(0, this, &PlayersPage::refresh);
}

void PlayersPage::showUsed(const QString& id) {
    last = id;
    if (!id.isEmpty() && std::ranges::find(rows, id, &Row::id) == rows.end() && std::ranges::find(keyboards.used(), id, &Keyboards::Keyboard::id) != keyboards.used().end()) {
        // The second keyboard.
        return void(QTimer::singleShot(0, this, &PlayersPage::refresh));
    }
    for (const auto& row : rows) row.mark->setText(!id.isEmpty() && row.id == id ? QString("<font color=\"%1\">\u25CF</font>").arg(palette().color(QPalette::Highlight).name()) : QString());
}

} // namespace app
