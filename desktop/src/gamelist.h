// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QAbstractListModel>
#include <QListView>
#include <QSortFilterProxyModel>
#include <QStyledItemDelegate>
#include <QTimer>

#include "covers.h"
#include "library.h"

namespace app {

/** Played not long ago: it goes in "Recent". */
bool isRecent(const Game& game);
/** Played long enough to say how long: it goes in "Most played". */
bool hasPlayTime(const Game& game);
/**
 * Some games never played, by path, in an order shuffled once a day, as on Android: the acclaimed ones come first
 * more often. It stays the same all day while the library changes.
 */
QStringList discoverGames(const std::vector<Game>& games, const QDate& day);
/** When it was played last, and how much. Empty: never. */
QStringList playedTexts(const Game& game);

/** The library's games, for the grid. */
class GameModel : public QAbstractListModel {
    Q_OBJECT

public:
    enum Role { PathRole = Qt::UserRole, FavoriteRole };

    GameModel(const Library& library, QObject* parent) : QAbstractListModel(parent), library(library) {}
    void reload() { beginResetModel(); endResetModel(); }
    /** Only this game changed. */
    void refresh(int row) { emit dataChanged(index(row), index(row)); }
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
    enum class Kind { All, Favorites, Recent, MostPlayed, Discover, Group };

    explicit GameFilter(QObject* parent) : QSortFilterProxyModel(parent) { setDynamicSortFilter(true); }
    void show(Kind kind, const QString& group = {});
    void search(const QString& text);
    /** The games of Discover, by path, in their order. */
    void setDiscover(const QStringList& games);

protected:
    bool filterAcceptsRow(int row, const QModelIndex& parent) const override;
    bool lessThan(const QModelIndex& left, const QModelIndex& right) const override;

private:
    const Game& gameAt(int row) const { return static_cast<const GameModel*>(sourceModel())->game(row); }

    Kind kind = Kind::All;
    QString group;
    QStringList words;
    QHash<QString, int> discover;
};

/** A game's cover with its name under it, or a row with its cover and what's known of it. */
class GameDelegate : public QStyledItemDelegate {
    Q_OBJECT

public:
    GameDelegate(Covers& covers, QObject* parent) : QStyledItemDelegate(parent), covers(covers) {}
    void setView(bool asList, int size) { list = asList; chosenSize = size; }
    int shownSize() const { return coverSize; }
    /** The grid's covers fill this width, in as many columns as brings them the closest to the chosen size. True: their size changed. */
    bool fit(int width, int spacing);
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    /** Where the star that makes a game a favorite is, in the game's place. */
    QRect starPlace(const QRect& item, const Game& game) const;
    static const Game& gameOf(const QModelIndex& index);

private:
    QRect coverArea(const QRect& item) const;
    /** The cover, or the box that is there without one, in its area. */
    QRect coverPlace(const QRect& area, const QPixmap& cover) const;
    void paintCover(QPainter& painter, const QStyleOptionViewItem& option, const QRect& area, const Game& game) const;
    void paintRow(QPainter& painter, const QStyleOptionViewItem& option, const QRect& text, const Game& game) const;
    void paintStar(QPainter& painter, const QRect& place, bool favorite, bool hovered) const;

    Covers& covers;
    /** At the size they're drawn. */
    mutable QPixmap fullStar, emptyStar;
    mutable int starPixels = 0;
    /** The user's, and the one they're drawn at: see fit(). */
    int chosenSize = 160, coverSize = 160;
    bool list = false;
};

/** The games, as a GameDelegate shows them. */
class GameGrid : public QListView {
    Q_OBJECT

signals:
    void starClicked(const QModelIndex& index);

public:
    explicit GameGrid(GameDelegate* delegate);
    void setView(bool list, int chosenSize);
    /** The covers' own, which the grid brings to fill its rows. */
    int shownSize() const { return delegate->shownSize(); }

protected:
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    bool viewportEvent(QEvent* event) override;

private:
    bool fit();
    /** The game whose star is here, if there's one. */
    QModelIndex starAt(const QPoint& point) const;

    GameDelegate* delegate;
    /** The game a finger is on: a tap opens it, and holding it shows its menu, as on Android. */
    QPersistentModelIndex tapped;
    QPoint tapPlace;
    QTimer hold;
    /** The star the button went down on. */
    QPersistentModelIndex pressedStar;
};

/** The sidebar's entries, with their number of games at the end. */
class SidebarDelegate : public QStyledItemDelegate {
    Q_OBJECT

public:
    enum Role { CountRole = Qt::UserRole + 10 };

    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    /** For the longest of [names] whole, with an icon of this size and a count of up to 999. */
    static int widthFor(const QStringList& names, const QFontMetrics& metrics, int iconSize);
};

} // namespace app
