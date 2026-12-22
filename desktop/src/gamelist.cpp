// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "gamelist.h"

#include <QPainter>
#include <QPainterPath>

#include "texts.h"

namespace app {

namespace {

constexpr int RECENT_GAMES_DAYS = 90;
constexpr int PADDING = 8;

QString playTime(qint64 seconds) {
    if (seconds < 60) return {};
    const auto minutes = seconds / 60;
    return minutes < 60 ? QString("%1 min").arg(minutes) : QString("%1 h %2 min").arg(minutes / 60).arg(minutes % 60);
}

} // namespace

bool isRecent(const Game& game) {
    return game.lastPlayed.isValid() && game.lastPlayed.daysTo(QDateTime::currentDateTime()) <= RECENT_GAMES_DAYS;
}

QVariant GameModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || size_t(index.row()) >= library.games().size()) return {};
    const auto& game = this->game(index.row());
    switch (role) {
        case Qt::DisplayRole: return game.title;
        case PathRole: return game.path;
        case Qt::ToolTipRole: {
            QStringList lines { game.title, systemName(*game.system) };
            if (!game.developer.isEmpty()) lines << game.developer;
            if (const auto time = playTime(game.secondsPlayed); !time.isEmpty()) lines << "Played " + time;
            lines << game.fileName;
            return lines.join('\n');
        }
        default: return {};
    }
}

void GameFilter::show(Kind newKind, const QString& newGroup) {
    kind = newKind;
    group = newGroup;
    invalidate();
    sort(0);
}

void GameFilter::search(const QString& text) {
    words = text.simplified().split(' ', Qt::SkipEmptyParts);
    invalidate();
}

bool GameFilter::filterAcceptsRow(int row, const QModelIndex&) const {
    const auto& game = gameAt(row);
    switch (kind) {
        case Kind::All: break;
        case Kind::Favorites: if (!game.favorite) return false; break;
        case Kind::Recent:
            if (!isRecent(game)) return false;
            break;
        case Kind::Group: if (systemGroup(*game.system) != group) return false; break;
    }
    return std::all_of(words.begin(), words.end(), [&](const QString& word) {
        return game.title.contains(word, Qt::CaseInsensitive) || game.fileName.contains(word, Qt::CaseInsensitive);
    });
}

bool GameFilter::lessThan(const QModelIndex& left, const QModelIndex& right) const {
    // The library is already in alphabetical order.
    if (kind == Kind::Recent) return gameAt(left.row()).lastPlayed > gameAt(right.row()).lastPlayed;
    return left.row() < right.row();
}

QSize GameDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const {
    return {coverSize + 2 * PADDING, coverSize + 2 * PADDING + 6 + option.fontMetrics.height() * 3};
}

void GameDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const {
    const auto* filter = static_cast<const QSortFilterProxyModel*>(index.model());
    const auto& game = static_cast<const GameModel*>(filter->sourceModel())->game(filter->mapToSource(index).row());
    const auto& palette = option.palette;
    painter->save();
    painter->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);

    const auto cell = option.rect.adjusted(2, 2, -2, -2);
    const bool selected = option.state & QStyle::State_Selected, hovered = option.state & QStyle::State_MouseOver;
    if (selected || hovered) {
        auto color = palette.color(QPalette::Highlight);
        color.setAlpha(selected ? 90 : 35);
        painter->setPen(Qt::NoPen);
        painter->setBrush(color);
        painter->drawRoundedRect(cell, 8, 8);
    }

    const QRect area(option.rect.left() + (option.rect.width() - coverSize) / 2, option.rect.top() + PADDING, coverSize, coverSize);
    if (const auto cover = covers.get(game); !cover.isNull()) {
        // Standing on the same line, whatever their shape.
        const auto size = cover.size().scaled(area.size(), Qt::KeepAspectRatio);
        const QRect place(area.left() + (area.width() - size.width()) / 2, area.bottom() + 1 - size.height(), size.width(), size.height());
        QPainterPath shape;
        shape.addRoundedRect(place, 5, 5);
        painter->setClipPath(shape);
        painter->drawPixmap(place, cover);
        painter->setClipping(false);
    } else {
        const auto box = area.adjusted(area.width() / 10, area.height() / 10, -area.width() / 10, 0);
        painter->setPen(Qt::NoPen);
        painter->setBrush(palette.color(QPalette::AlternateBase));
        painter->drawRoundedRect(box, 6, 6);
        const int side = coverSize * 2 / 5;
        const QPixmap icon(":/systems/" + systemGroup(*game.system) + ".png");
        painter->setOpacity(0.6);
        painter->drawPixmap(QRect(box.center().x() - side / 2, box.center().y() - side / 2, side, side), icon);
        painter->setOpacity(1);
        if (covers.isDownloading(game)) {
            painter->setPen(palette.color(QPalette::PlaceholderText));
            painter->drawText(box.adjusted(4, 0, -4, -6), Qt::AlignBottom | Qt::AlignHCenter,
                              option.fontMetrics.elidedText("Downloading...", Qt::ElideRight, box.width() - 8));
        }
    }
    if (game.favorite) {
        auto font = option.font;
        font.setPixelSize(std::max(14, coverSize / 8));
        painter->setFont(font);
        painter->setPen(QPen(QColor(0, 0, 0, 160)));
        painter->drawText(area.adjusted(0, 1, -4, 0), Qt::AlignTop | Qt::AlignRight, "\u2605");
        painter->setPen(QColor(255, 200, 60));
        painter->drawText(area.adjusted(0, 0, -5, 0), Qt::AlignTop | Qt::AlignRight, "\u2605");
        painter->setFont(option.font);
    }

    // Up to two lines of name, then the system.
    const int line = option.fontMetrics.height();
    const QRect text(cell.left() + 4, area.bottom() + 6, cell.width() - 8, line);
    QTextOption wrap(Qt::AlignHCenter);
    auto first = game.title, second = QString();
    if (option.fontMetrics.horizontalAdvance(first) > text.width()) {
        qsizetype cut = -1;
        for (auto space = first.indexOf(' '); space > 0; space = first.indexOf(' ', space + 1)) {
            if (option.fontMetrics.horizontalAdvance(first.left(space)) > text.width()) break;
            cut = space;
        }
        if (cut > 0) {
            second = option.fontMetrics.elidedText(first.mid(cut + 1), Qt::ElideRight, text.width());
            first.truncate(cut);
        } else {
            first = option.fontMetrics.elidedText(first, Qt::ElideRight, text.width());
        }
    }
    painter->setPen(palette.color(QPalette::Text));
    painter->drawText(text, Qt::AlignCenter, first);
    if (!second.isEmpty()) painter->drawText(text.translated(0, line), Qt::AlignCenter, second);
    painter->setPen(palette.color(QPalette::PlaceholderText));
    painter->drawText(text.translated(0, second.isEmpty() ? line : 2 * line), Qt::AlignCenter,
                      option.fontMetrics.elidedText(systemName(*game.system), Qt::ElideRight, text.width()));
    painter->restore();
}

} // namespace app
