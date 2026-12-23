// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "playersdialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

#include "keyboards.h"
#include "settings.h"

namespace app {

namespace {

#ifdef _WIN32
constexpr bool SEVERAL_KEYBOARDS = true;
#else
constexpr bool SEVERAL_KEYBOARDS = false;
#endif

} // namespace

PlayersDialog::PlayersDialog(Settings& settings, const Keyboards& keyboards, const std::vector<Controls::Gamepad>& gamepads, QWidget* parent)
        : QDialog(parent), settings(settings), keyboards(keyboards), gamepads(gamepads) {
    setWindowTitle("Players");
    auto* note = new QLabel(QString("Press a button on a gamepad%1 to see which one it is. Several can be the same player.")
                                    .arg(SEVERAL_KEYBOARDS ? ", or a key on a keyboard," : ""));
    note->setWordWrap(true);
    note->setMinimumWidth(460);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    // The keys pressed to try a keyboard aren't for the window.
    buttons->button(QDialogButtonBox::Close)->setAutoDefault(false);
    buttons->button(QDialogButtonBox::Close)->setFocusPolicy(Qt::TabFocus);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
    auto* layout = new QVBoxLayout(this);
    layout->setSizeConstraint(QLayout::SetFixedSize);
    layout->addWidget(note);
    layout->addSpacing(6);
    layout->addWidget(buttons);
    refresh();
    setFocus();
}

void PlayersDialog::refresh() {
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
        if (!automatic.isEmpty()) choice->addItem(automatic, QVariant());
        for (int i = 0; i < Controls::PLAYERS; i++) choice->addItem(QString("Player %1").arg(i + 1), i);
        choice->addItem("Not used", Controls::NOBODY);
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
        add(id, name, own ? QString("Automatic") : pad.player < 0 ? QString("Automatic: not used") : QString("Automatic: player %1").arg(pad.player + 1), own,
            [this, id](std::optional<int> player) { settings.setPlayerOf(id, player); });
    }
    // One is just the keyboard.
    const auto& used = keyboards.used();
    const bool several = used.size() > 1 || std::ranges::any_of(used, [&](const auto& each) { return settings.playerOf(KEYBOARD_PLAYER + each.id).has_value(); });
    add(several ? QString("-") : used.empty() ? QString() : used.front().id, several ? "Keyboards" : "Keyboard", {}, settings.keyboardPlayer(),
        [this](std::optional<int> player) { settings.setKeyboardPlayer(*player); });
    for (const auto& each : used) {
        if (!several) break;
        const auto id = KEYBOARD_PLAYER + each.id;
        add(each.id, "    " + each.name, "As above", settings.playerOf(id), [this, id](std::optional<int> player) { settings.setPlayerOf(id, player); });
    }
    static_cast<QVBoxLayout*>(layout())->insertWidget(1, table);
    showUsed(last);
}

void PlayersDialog::setGamepads(const std::vector<Controls::Gamepad>& now) {
    gamepads = now;
    // Not while one of its lists is still telling what was chosen.
    QTimer::singleShot(0, this, &PlayersDialog::refresh);
}

void PlayersDialog::showUsed(const QString& id) {
    last = id;
    if (!id.isEmpty() && std::ranges::find(rows, id, &Row::id) == rows.end() && std::ranges::find(keyboards.used(), id, &Keyboards::Keyboard::id) != keyboards.used().end()) {
        // The second keyboard.
        return void(QTimer::singleShot(0, this, &PlayersDialog::refresh));
    }
    for (const auto& row : rows) row.mark->setText(!id.isEmpty() && row.id == id ? QString("<font color=\"%1\">\u25CF</font>").arg(palette().color(QPalette::Highlight).name()) : QString());
}

} // namespace app
