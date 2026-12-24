// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "statesdialog.h"

#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

#include "theme.h"
#include "translate.h"

namespace app {

namespace {

enum Role { SlotRole = Qt::UserRole, WhenRole, PictureRole };

constexpr int COLUMNS = 3, MARGIN = 6, GAP = 4;
constexpr QSize SMALLEST(128, 96), BIGGEST(256, 192);

class StateDelegate : public QStyledItemDelegate {
public:
    StateDelegate(QSize picture, QObject* parent) : QStyledItemDelegate(parent), size(picture) {}

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const override {
        return {size.width() + 2 * MARGIN, size.height() + 2 * option.fontMetrics.height() + 3 * MARGIN};
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        const bool selected = option.state & QStyle::State_Selected, enabled = option.state & QStyle::State_Enabled;
        const auto& colors = option.palette;
        painter->save();
        painter->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        painter->setPen(Qt::NoPen);
        if (selected || (enabled && (option.state & QStyle::State_MouseOver))) {
            painter->setBrush(colors.color(QPalette::Active, selected ? QPalette::Highlight : QPalette::Midlight));
            painter->drawRoundedRect(option.rect, 7, 7);
        }
        const QRect area(option.rect.topLeft() + QPoint(MARGIN, MARGIN), size);
        QPainterPath shape;
        shape.addRoundedRect(area, 4, 4);
        painter->setClipPath(shape);
        const auto picture = index.data(PictureRole).value<QPixmap>();
        // The bars of the consoles with another shape.
        if (picture.isNull()) {
            auto shade = colors.color(QPalette::Active, QPalette::Text);
            shade.setAlphaF(0.07f);
            painter->fillRect(area, shade);
        } else {
            painter->fillRect(area, Qt::black);
            if (!enabled) painter->setOpacity(0.4);
            QRect place({}, picture.size().scaled(area.size(), Qt::KeepAspectRatio));
            place.moveCenter(area.center());
            painter->drawPixmap(place, picture);
            painter->setOpacity(1);
        }
        painter->setClipping(false);
        const int line = option.fontMetrics.height();
        const QRect text(area.left(), area.bottom() + MARGIN / 2 + 1, area.width(), line);
        const auto group = enabled ? QPalette::Active : QPalette::Disabled;
        auto color = colors.color(group, selected ? QPalette::HighlightedText : QPalette::Text);
        painter->setPen(color);
        painter->drawText(text, Qt::AlignLeft | Qt::AlignVCenter, index.data(Qt::DisplayRole).toString());
        if (selected) color.setAlphaF(0.75f);
        else color = colors.color(group, QPalette::PlaceholderText);
        painter->setPen(color);
        painter->drawText(text.translated(0, line), Qt::AlignLeft | Qt::AlignVCenter,
                          option.fontMetrics.elidedText(index.data(WhenRole).toString(), Qt::ElideRight, text.width()));
        painter->restore();
    }

private:
    /** Of each picture. */
    const QSize size;
};

} // namespace

StatesDialog::StatesDialog(const std::vector<StateSlot>& states, bool toLoad, int current, QWidget* window)
        : Veil(window), card(new QFrame), list(new QListWidget), states(states) {
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowModality(Qt::WindowModal);
    setWindowTitle(toLoad ? tl("Load state") : tl("Save state"));
    card->setObjectName("card");
    auto* title = new QLabel(windowTitle());
    auto font = title->font();
    font.setPointSizeF(font.pointSizeF() * 1.35);
    font.setBold(true);
    title->setFont(font);
    auto* close = new QToolButton;
    close->setIcon(icon("close"));
    close->setFocusPolicy(Qt::NoFocus);
    close->setToolTip(tl("Close"));
    connect(close, &QToolButton::clicked, this, &QDialog::reject);

    // As big as the window lets them.
    list->setObjectName("states");
    list->ensurePolished();
    const int rows = (int(states.size()) + COLUMNS - 1) / COLUMNS;
    const QSize around(2 * MARGIN + GAP, 2 * list->fontMetrics().height() + 3 * MARGIN + GAP);
    const QSize room((window->width() - 80) / COLUMNS - around.width(), (window->height() - 130) / rows - around.height());
    const auto picture = QSize(4, 3).scaled(room, Qt::KeepAspectRatio).expandedTo(SMALLEST).boundedTo(BIGGEST);
    list->setItemDelegate(new StateDelegate(picture, list));
    list->setViewMode(QListView::IconMode);
    list->setMovement(QListView::Static);
    list->setResizeMode(QListView::Adjust);
    list->setUniformItemSizes(true);
    list->setGridSize(picture + around);
    list->setFrameShape(QFrame::NoFrame);
    list->setMouseTracking(true);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    const int full = rows * (picture + around).height() + GAP, height = std::min(full, std::max(160, window->height() - 100));
    list->setVerticalScrollBarPolicy(height < full ? Qt::ScrollBarAlwaysOn : Qt::ScrollBarAlwaysOff);
    list->setFixedSize(COLUMNS * (picture + around).width() + GAP + (height < full ? 14 : 0), height);
    for (const auto& state : states) {
        auto* item = new QListWidgetItem(state.name, list);
        item->setData(SlotRole, state.slot);
        item->setData(WhenRole, state.when);
        item->setData(PictureRole, state.picture);
        if (!state.choosable) item->setFlags(Qt::NoItemFlags);
        else if (state.slot == current || list->currentItem() == nullptr) list->setCurrentItem(item);
    }
    // A greyed one is also clicked, and the current one stays another.
    connect(list, &QListWidget::itemClicked, this, [this](const QListWidgetItem* item) { if (item == list->currentItem()) choose(); });
    list->installEventFilter(this);

    auto* top = new QHBoxLayout;
    top->setContentsMargins(MARGIN, 0, 0, 0);
    top->addWidget(title, 1);
    top->addWidget(close);
    auto* inside = new QVBoxLayout(card);
    inside->setContentsMargins(14, 10, 14, 12);
    inside->addLayout(top);
    inside->addWidget(list);
    if (std::ranges::any_of(states, [](const auto& state) { return !state.earlier.empty(); })) {
        list->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(list, &QWidget::customContextMenuRequested, this, &StatesDialog::showEarlier);
        auto* hint = new QLabel(tl("Right-click the autosave for the earlier ones."));
        hint->setForegroundRole(QPalette::PlaceholderText);
        hint->setContentsMargins(MARGIN, 0, 0, 0);
        inside->addWidget(hint);
    }
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(card, 0, Qt::AlignCenter);
    // The window's size, however small it is.
    layout->setSizeConstraint(QLayout::SetNoConstraint);
    list->setFocus();
}

void StatesDialog::choose() {
    const auto* item = list->currentItem();
    if (item == nullptr || !(item->flags() & Qt::ItemIsEnabled)) return;
    const int slot = item->data(SlotRole).toInt();
    accept();
    emit chosen(slot);
}

void StatesDialog::showEarlier(const QPoint& place) {
    const auto* item = list->itemAt(place);
    if (item == nullptr) return;
    const auto& state = states[size_t(list->row(item))];
    if (state.earlier.empty()) return;
    QMenu menu(this);
    // Tall enough to tell them apart.
    menu.setStyleSheet("QMenu { icon-size: 128px 96px; }");
    for (const auto& earlier : state.earlier) {
        QPixmap picture(128, 96);
        picture.fill(Qt::black);
        const auto small = earlier.picture.isNull() ? QPixmap() : earlier.picture.scaled(picture.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        if (!small.isNull()) QPainter(&picture).drawPixmap((picture.width() - small.width()) / 2, (picture.height() - small.height()) / 2, small);
        menu.addAction(picture, earlier.name + "  -  " + earlier.when)->setData(earlier.slot);
    }
    if (const auto* action = menu.exec(list->viewport()->mapToGlobal(place))) {
        const int slot = action->data().toInt();
        accept();
        emit chosen(slot);
    }
}

void StatesDialog::mousePressEvent(QMouseEvent* event) {
    // Outside of it.
    if (!card->geometry().contains(event->position().toPoint())) reject();
}

bool StatesDialog::eventFilter(QObject* object, QEvent* event) {
    if (object == list && event->type() == QEvent::KeyPress) {
        const auto& key = *static_cast<QKeyEvent*>(event);
        if (key.key() == Qt::Key_Return || key.key() == Qt::Key_Enter || key.key() == Qt::Key_Space) {
            if (!key.isAutoRepeat()) choose();
            return true;
        }
    }
    return Veil::eventFilter(object, event);
}

} // namespace app
