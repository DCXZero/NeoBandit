// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QAbstractListModel>
#include <QListView>
#include <QSortFilterProxyModel>
#include <QStyledItemDelegate>

#include "covers.h"
#include "library.h"

namespace app {

/** Played not long ago: it goes in "Recent". */
bool isRecent(const Game& game);

/** The library's games, for the grid. */
class GameModel : public QAbstractListModel {
    Q_OBJECT

public:
    enum Role { PathRole = Qt::UserRole };

    GameModel(const Library& library, QObject* parent) : QAbstractListModel(parent), library(library) {}
    void reload() { beginResetModel(); endResetModel(); }
    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : int(library.games().size()); }
    QVariant data(const QModelIndex& index, int role) const override;
    const Game& game(int row) const { return library.games()[size_t(row)]; }

private:
    const Library& library;
};

/** What the sidebar and the search box leave. */
class GameFilter : public QSortFilterProxyModel {
    Q_OBJECT

public:
    enum class Kind { All, Favorites, Recent, Group };

    explicit GameFilter(QObject* parent) : QSortFilterProxyModel(parent) { setDynamicSortFilter(true); }
    void show(Kind kind, const QString& group = {});
    void search(const QString& text);

protected:
    bool filterAcceptsRow(int row, const QModelIndex& parent) const override;
    bool lessThan(const QModelIndex& left, const QModelIndex& right) const override;

private:
    const Game& gameAt(int row) const { return static_cast<const GameModel*>(sourceModel())->game(row); }

    Kind kind = Kind::All;
    QString group;
    QStringList words;
};

/** A game's cover with its name under it. */
class GameDelegate : public QStyledItemDelegate {
    Q_OBJECT

public:
    GameDelegate(Covers& covers, QObject* parent) : QStyledItemDelegate(parent), covers(covers) {}
    void setCoverSize(int size) { coverSize = size; }
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;

private:
    Covers& covers;
    int coverSize = 160;
};

} // namespace app
