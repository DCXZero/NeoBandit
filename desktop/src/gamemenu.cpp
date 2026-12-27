// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "gamemenu.h"

#include <SDL3/SDL.h>

#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

#include "bindings.h"
#include "card.h"
#include "gamelist.h"
#include "messages.h"
#include "theme.h"
#include "translate.h"

namespace app {

GameMenu::GameMenu(const QString& title, const QString& system, std::function<std::vector<MenuItem>()> first, const QRect& place, QWidget* parent)
        : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint) {
    setWindowTitle(tl("Game menu"));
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
    heading->setWordWrap(true);
    list = new QListWidget;
    list->setObjectName("sidebar");
    list->setFrameShape(QFrame::NoFrame);
    list->setIconSize({24, 24});
    list->setItemDelegate(new SidebarDelegate(list));
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->ensurePolished();
    list->installEventFilter(this);
    // A greyed one is also clicked, and the current one stays another.
    connect(list, &QListWidget::itemClicked, this, [this](const QListWidgetItem* item) {
        const int row = list->row(item);
        if (isIdle(row)) return;
        list->setCurrentRow(row);
        choose();
    });
    scrollByTouch(list);
    list->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(list, &QWidget::customContextMenuRequested, this, [this](const QPoint& at) {
        if (const auto* item = list->itemAt(at)) {
            list->setCurrentRow(list->row(item));
            openMore();
        }
    });

    texts = new QVBoxLayout;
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
    emit gameSeen(pages.back().seesGame);
    heading->setText(pages.back().title);
    delete std::exchange(warning, nullptr);
    if (!pages.back().warning.isEmpty()) {
        warning = warningBox(pages.back().warning);
        texts->addWidget(warning);
    }
    items = pages.back().items();
    list->clear();
    const bool pictures = std::ranges::any_of(items, [](const auto& item) { return !item.picture.isNull(); });
    list->setIconSize(pictures ? QSize(80, 60) : QSize(24, 24));
    for (const auto& item : items) {
        auto* shown = new QListWidgetItem(item.text, list);
        if (!item.icon.isEmpty()) shown->setIcon(icon(item.icon));
        if (pictures) {
            QIcon picture(item.picture);
            // As in the states' window: Qt's own would be bright.
            QPixmap dim(item.picture.size());
            dim.fill(Qt::transparent);
            QPainter painter(&dim);
            painter.setOpacity(0.4);
            painter.drawPixmap(0, 0, item.picture);
            painter.end();
            picture.addPixmap(dim, QIcon::Disabled);
            shown->setIcon(picture);
        }
        // The same with an icon or without.
        shown->setSizeHint({0, pictures ? 70 : 36});
        const auto detail = item.page || item.more ? item.detail + (item.detail.isEmpty() ? "" : "  ") + "\u203A" : item.chosen ? QString("\u2713") : item.detail;
        // The space: with nothing there it would be drawn as a title.
        shown->setData(SidebarDelegate::CountRole, detail.isEmpty() ? QString(" ") : detail);
        // Still selectable when there is more behind it.
        if (item.disabled) shown->setFlags(item.more ? Qt::ItemIsSelectable : Qt::NoItemFlags);
    }
    for (int i = 0; row < 0 && i < int(items.size()); i++) if (items[size_t(i)].chosen) row = i;
    list->setCurrentRow(std::clamp(row, 0, std::max(0, list->count() - 1)));
    if (!items.empty() && isIdle(list->currentRow())) move(1);
}

void GameMenu::move(int by) {
    int row = list->currentRow();
    for (int i = 0; i < list->count(); i++) {
        row = (row + by + list->count()) % list->count();
        if (!isIdle(row)) return list->setCurrentRow(row);
    }
}

bool GameMenu::isIdle(int row) const { return row >= 0 && items[size_t(row)].disabled && !items[size_t(row)].more; }

void GameMenu::right() {
    const int row = list->currentRow();
    if (row >= 0 && items[size_t(row)].page) choose();
    else openMore();
}

void GameMenu::choose() {
    const int row = list->currentRow();
    if (row < 0 || row >= int(items.size())) return;
    // Its list may be made again.
    const auto item = items[size_t(row)];
    if (item.disabled) return openMore();
    if (item.back) return back();
    pages.back().row = row;
    if (item.page) {
        pages.push_back({item.pageTitle.isEmpty() ? item.text : item.pageTitle, item.page, 0, item.pageWarning, item.pageSeesGame});
        show(-1);
    } else if (item.stays) {
        item.does();
        show(row);
    } else {
        chosen = item.does;
        accept();
    }
}

void GameMenu::openMore() {
    const int row = list->currentRow();
    if (row < 0 || row >= int(items.size())) return;
    const auto item = items[size_t(row)];
    if (!item.more) return;
    pages.back().row = row;
    pages.push_back({item.pageTitle, item.more});
    show(0);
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
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: case axisCode(SDL_GAMEPAD_AXIS_LEFTX, true): right(); break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: case axisCode(SDL_GAMEPAD_AXIS_LEFTX, false): if (pages.size() > 1) back(); break;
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
        case Qt::Key_Right: case Qt::Key_D: right(); break;
        case Qt::Key_Left: case Qt::Key_A: if (pages.size() > 1) back(); break;
        case Qt::Key_Escape: case Qt::Key_Backspace: if (!key.isAutoRepeat()) back(); break;
        default: return QDialog::eventFilter(object, event);
    }
    return true;
}

} // namespace app
