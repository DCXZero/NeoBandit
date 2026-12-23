// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "statespopup.h"

#include <QKeyEvent>
#include <QListWidget>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include <algorithm>

namespace app {

namespace {

enum Role { SlotRole = Qt::UserRole, WhenRole, PictureRole };

constexpr int COLUMNS = 3, MARGIN = 6, GAP = 4;
constexpr QSize PICTURE(168, 126);

class StateDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const override {
        return {PICTURE.width() + 2 * MARGIN, PICTURE.height() + 2 * option.fontMetrics.height() + 3 * MARGIN};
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
        const QRect area(option.rect.topLeft() + QPoint(MARGIN, MARGIN), PICTURE);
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
            QRect place({}, picture.size().scaled(area.size(), Qt::KeepAspectRatio));
            place.moveCenter(area.center());
            painter->drawPixmap(place, picture);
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
};

} // namespace

StatesPopup::StatesPopup(const std::vector<StateSlot>& states, bool onlyUsed, int current, QWidget* parent)
        : QFrame(parent, Qt::Popup), list(new QListWidget) {
    setAttribute(Qt::WA_DeleteOnClose);
    // Its own button closes it, and doesn't open it again.
    setAttribute(Qt::WA_NoMouseReplay);
    setObjectName("popup");
    list->setItemDelegate(new StateDelegate(list));
    list->setViewMode(QListView::IconMode);
    list->setMovement(QListView::Static);
    list->setResizeMode(QListView::Adjust);
    list->setUniformItemSizes(true);
    list->setFrameShape(QFrame::NoFrame);
    list->setObjectName("states");
    list->setMouseTracking(true);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    for (const auto& state : states) {
        auto* item = new QListWidgetItem(state.name, list);
        item->setData(SlotRole, state.slot);
        item->setData(WhenRole, state.when);
        item->setData(PictureRole, state.picture);
        if (onlyUsed && !state.used) item->setFlags(Qt::NoItemFlags);
        else if (state.slot == current || list->currentItem() == nullptr) list->setCurrentItem(item);
    }
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->addWidget(list);
    list->ensurePolished();
    const QSize cell(PICTURE.width() + 2 * MARGIN + GAP, PICTURE.height() + 2 * list->fontMetrics().height() + 3 * MARGIN + GAP);
    list->setGridSize(cell);
    const int rows = (int(states.size()) + COLUMNS - 1) / COLUMNS;
    list->setFixedSize(COLUMNS * cell.width() + GAP, rows * cell.height() + GAP);
    connect(list, &QListWidget::itemClicked, this, &StatesPopup::choose);
    list->installEventFilter(this);
}

void StatesPopup::openAt(const QPoint& place) {
    const auto* screen = parentWidget()->screen();
    const auto room = screen->availableGeometry();
    adjustSize();
    if (height() > room.height()) {
        // A small screen.
        list->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        list->setFixedSize(list->width() + 14, list->height() - (height() - room.height()));
        adjustSize();
    }
    move(std::clamp(place.x(), room.left(), std::max(room.left(), room.right() - width())),
         std::clamp(place.y(), room.top(), std::max(room.top(), room.bottom() - height())));
    show();
    list->setFocus();
}

void StatesPopup::choose() {
    const auto* item = list->currentItem();
    if (item == nullptr || !(item->flags() & Qt::ItemIsEnabled)) return;
    const int slot = item->data(SlotRole).toInt();
    close();
    emit chosen(slot);
}

void StatesPopup::hideEvent(QHideEvent* event) {
    QFrame::hideEvent(event);
    emit closed();
}

bool StatesPopup::eventFilter(QObject* object, QEvent* event) {
    if (event->type() == QEvent::KeyPress) {
        const auto& key = *static_cast<QKeyEvent*>(event);
        if (key.key() == Qt::Key_Return || key.key() == Qt::Key_Enter || key.key() == Qt::Key_Space) {
            if (!key.isAutoRepeat()) choose();
            return true;
        }
    }
    return QFrame::eventFilter(object, event);
}

} // namespace app
