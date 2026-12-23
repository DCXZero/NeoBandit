// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "gamemenu.h"

#include <SDL3/SDL.h>

#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QVBoxLayout>

#include <algorithm>

#include "bindings.h"
#include "gamelist.h"
#include "theme.h"

namespace app {

GameMenu::GameMenu(const QString& title, const QString& system, std::function<std::vector<MenuItem>()> first, const QRect& place, QWidget* parent)
        : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint) {
    setWindowTitle("Game menu");
    // A column on the left: the picture is still there to see a filter's effect.
    setFixedSize(std::min(340, place.width()), place.height());
    QWidget::move(place.topLeft());

    auto* name = new QLabel(title);
    name->setTextFormat(Qt::PlainText);
    name->setWordWrap(true);
    auto font = name->font();
    font.setPointSizeF(font.pointSizeF() * 1.35);
    font.setBold(true);
    name->setFont(font);
    heading = new QLabel;
    heading->setTextFormat(Qt::PlainText);
    heading->setForegroundRole(QPalette::PlaceholderText);
    list = new QListWidget;
    list->setObjectName("sidebar");
    list->setFrameShape(QFrame::NoFrame);
    list->setIconSize({24, 24});
    list->setItemDelegate(new SidebarDelegate(list));
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->ensurePolished();
    list->installEventFilter(this);
    connect(list, &QListWidget::itemClicked, this, &GameMenu::choose);

    auto* texts = new QVBoxLayout;
    texts->setContentsMargins(18, 20, 18, 8);
    texts->addWidget(name);
    texts->addWidget(heading);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addLayout(texts);
    layout->addWidget(list, 1);

    pages.push_back({system, std::move(first)});
    show(0);
    list->setFocus();
}

void GameMenu::show(int row) {
    heading->setText(pages.back().title);
    items = pages.back().items();
    list->clear();
    const bool pictures = std::ranges::any_of(items, [](const auto& item) { return !item.picture.isNull(); });
    list->setIconSize(pictures ? QSize(80, 60) : QSize(24, 24));
    for (const auto& item : items) {
        auto* shown = new QListWidgetItem(item.text, list);
        if (!item.icon.isEmpty()) shown->setIcon(icon(item.icon));
        if (pictures) shown->setIcon(item.picture);
        // The same with an icon or without.
        shown->setSizeHint({0, pictures ? 70 : 36});
        const auto detail = item.page ? item.detail + (item.detail.isEmpty() ? "" : "  ") + "\u203A" : item.chosen ? QString("\u2713") : item.detail;
        // The space: with nothing there it would be drawn as a title.
        shown->setData(SidebarDelegate::CountRole, detail.isEmpty() ? QString(" ") : detail);
    }
    for (int i = 0; row < 0 && i < int(items.size()); i++) if (items[size_t(i)].chosen) row = i;
    list->setCurrentRow(std::clamp(row, 0, std::max(0, list->count() - 1)));
}

void GameMenu::move(int by) {
    if (list->count() > 0) list->setCurrentRow((list->currentRow() + by + list->count()) % list->count());
}

void GameMenu::choose() {
    const int row = list->currentRow();
    if (row < 0 || row >= int(items.size())) return;
    // Its list may be made again.
    const auto item = items[size_t(row)];
    pages.back().row = row;
    if (item.page) {
        pages.push_back({item.text, item.page});
        show(-1);
    } else if (item.stays) {
        item.does();
        show(row);
    } else {
        chosen = item.does;
        accept();
    }
}

void GameMenu::back() {
    if (pages.size() < 2) return reject();
    pages.pop_back();
    show(pages.back().row);
}

void GameMenu::gamepadPressed(int code) {
    switch (code) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP: case axisCode(SDL_GAMEPAD_AXIS_LEFTY, false): move(-1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: case axisCode(SDL_GAMEPAD_AXIS_LEFTY, true): move(1); break;
        case SDL_GAMEPAD_BUTTON_SOUTH: choose(); break;
        case SDL_GAMEPAD_BUTTON_EAST: back(); break;
        case SDL_GAMEPAD_BUTTON_START: reject(); break;
        default: break;
    }
}

bool GameMenu::eventFilter(QObject* object, QEvent* event) {
    if (event->type() != QEvent::KeyPress) return QDialog::eventFilter(object, event);
    const auto& key = *static_cast<QKeyEvent*>(event);
    switch (key.key()) {
        case Qt::Key_Up: case Qt::Key_W: move(-1); break;
        case Qt::Key_Down: case Qt::Key_S: move(1); break;
        case Qt::Key_Return: case Qt::Key_Enter: case Qt::Key_Space: if (!key.isAutoRepeat()) choose(); break;
        case Qt::Key_Right: if (list->currentRow() >= 0 && items[size_t(list->currentRow())].page) choose(); break;
        case Qt::Key_Left: if (pages.size() > 1) back(); break;
        case Qt::Key_Escape: case Qt::Key_Backspace: if (!key.isAutoRepeat()) back(); break;
        default: return QDialog::eventFilter(object, event);
    }
    return true;
}

} // namespace app
