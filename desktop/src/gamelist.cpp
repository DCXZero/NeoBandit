// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "gamelist.h"

#include <QApplication>
#include <QCryptographicHash>
#include <QHelpEvent>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScrollBar>
#include <QScroller>
#include <QStyleHints>
#include <QToolTip>
#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <limits>

#include "texts.h"
#include "translate.h"

namespace app {

namespace {

constexpr int RECENT_GAMES_DAYS = 90;
constexpr int DISCOVER_GAMES = 30;
/** Out of 100, when a game's isn't known; and how much more makes it twice as likely to be picked. */
constexpr int UNKNOWN_SCORE = 30;
constexpr double SCORE_DOUBLING = 12.5;
constexpr int PADDING = 8;
/** Over and under each row's cover. */
constexpr int ROW_PADDING = 4;
constexpr int LIST_STAR = 24;

QString playTime(qint64 seconds) {
    if (seconds < 60) return {};
    const auto minutes = seconds / 60;
    return minutes < 60 ? tl("%1 min").arg(minutes) : tl("%1 h %2 min").arg(minutes / 60).arg(minutes % 60);
}

} // namespace

bool isRecent(const Game& game) {
    return game.lastPlayed.isValid() && game.lastPlayed.daysTo(QDateTime::currentDateTime()) <= RECENT_GAMES_DAYS;
}

bool hasPlayTime(const Game& game) { return !playTime(game.secondsPlayed).isEmpty(); }

QStringList discoverGames(const std::vector<Game>& games, const QDate& day) {
    std::vector<std::pair<double, const Game*>> order;
    for (const auto& game : games) {
        if (game.lastPlayed.isValid()) continue;
        // A weighted random key (Efraimidis-Spirakis): the highest win. Each game's number depends only on the day and its name.
        const auto text = QString::number(day.toJulianDay()) + '/' + QString::fromStdString(game.system->id) + '/' + game.fileName;
        const auto hash = QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Md5);
        const double random = (double(qFromBigEndian<quint32>(hash.constData())) + 1) / (double(std::numeric_limits<quint32>::max()) + 2);
        const double weight = std::pow(2.0, (game.score.value_or(UNKNOWN_SCORE) - 50) / SCORE_DOUBLING);
        order.emplace_back(std::log(random) / weight, &game);
    }
    const auto end = order.begin() + std::ptrdiff_t(std::min(order.size(), size_t(DISCOVER_GAMES)));
    std::partial_sort(order.begin(), end, order.end(), [](const auto& one, const auto& other) { return one.first > other.first; });
    QStringList paths;
    for (auto place = order.begin(); place != end; ++place) paths << place->second->path;
    return paths;
}

QStringList playedTexts(const Game& game) {
    QStringList texts;
    if (game.lastPlayed.isValid()) texts << tl("Last played %1").arg(QLocale().toString(game.lastPlayed.date(), QLocale::ShortFormat));
    if (const auto time = playTime(game.secondsPlayed); !time.isEmpty()) texts << tl("Played %1").arg(time);
    return texts;
}

QVariant GameModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || size_t(index.row()) >= library.games().size()) return {};
    const auto& game = this->game(index.row());
    switch (role) {
        case Qt::DisplayRole: return game.title;
        case PathRole: return game.path;
        case FavoriteRole: return game.favorite;
        case Qt::ToolTipRole: {
            QStringList lines { game.title, systemName(*game.system) };
            if (!game.developer.isEmpty()) lines << game.developer;
            if (const auto time = playTime(game.secondsPlayed); !time.isEmpty()) lines << tl("Played %1").arg(time);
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

void GameFilter::setDiscover(const QStringList& games) {
    discover.clear();
    for (const auto& path : games) discover.insert(path, int(discover.size()));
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
        case Kind::MostPlayed: if (!hasPlayTime(game)) return false; break;
        case Kind::Discover: if (!discover.contains(game.path)) return false; break;
        case Kind::Group: if (systemGroup(*game.system) != group) return false; break;
    }
    return std::all_of(words.begin(), words.end(), [&](const QString& word) {
        return game.title.contains(word, Qt::CaseInsensitive) || game.usualTitle.contains(word, Qt::CaseInsensitive) || game.fileName.contains(word, Qt::CaseInsensitive);
    });
}

bool GameFilter::lessThan(const QModelIndex& left, const QModelIndex& right) const {
    // The library is already in alphabetical order.
    if (kind == Kind::Recent) return gameAt(left.row()).lastPlayed > gameAt(right.row()).lastPlayed;
    if (kind == Kind::MostPlayed && gameAt(left.row()).secondsPlayed != gameAt(right.row()).secondsPlayed) {
        return gameAt(left.row()).secondsPlayed > gameAt(right.row()).secondsPlayed;
    }
    if (kind == Kind::Discover) return discover.value(gameAt(left.row()).path) < discover.value(gameAt(right.row()).path);
    return left.row() < right.row();
}

bool GameDelegate::fit(int width, int spacing) {
    // One pixel less: Qt moves a column that fits exactly to the next row.
    const int around = 2 * PADDING + spacing, room = width - spacing - 1;
    const int columns = std::max(1, int(std::lround(double(room) / (chosenSize + around))));
    return std::exchange(coverSize, list ? chosenSize : std::max(room / columns - around, 1)) != coverSize;
}

void GameGrid::setView(bool list, int chosenSize) {
    delegate->setView(list, chosenSize);
    setViewMode(list ? ListMode : IconMode);
    setResizeMode(Adjust);
    setMovement(Static);
    // Also asks for the sizes again.
    setSpacing(list ? 1 : 2);
    if (fit()) scheduleDelayedItemsLayout();
}

void GameGrid::resizeEvent(QResizeEvent* event) {
    if (fit()) scheduleDelayedItemsLayout();
    QListView::resizeEvent(event);
}

/** With room for the scroll bar even when there's none: it would come and go. */
bool GameGrid::fit() { return delegate->fit(maximumViewportSize().width() - verticalScrollBar()->sizeHint().width(), spacing()); }

QModelIndex GameGrid::starAt(const QPoint& point) const {
    const auto index = indexAt(point);
    // A little around it counts too.
    return index.isValid() && delegate->starPlace(visualRect(index), GameDelegate::gameOf(index)).adjusted(-4, -4, 4, 4).contains(point) ? index : QModelIndex();
}

GameGrid::GameGrid(GameDelegate* delegate) : delegate(delegate) {
    setItemDelegate(delegate);
    hold.setSingleShot(true);
    hold.setInterval(QApplication::styleHints()->mousePressAndHoldInterval());
    connect(&hold, &QTimer::timeout, this, [this] {
        if (std::exchange(tapped, {}).isValid()) emit customContextMenuRequested(tapPlace);
    });
    // The finger moves the list.
    connect(QScroller::scroller(viewport()), &QScroller::stateChanged, this, [this](QScroller::State state) {
        if (state != QScroller::Dragging) return;
        hold.stop();
        tapped = QModelIndex();
    });
}

void GameGrid::mousePressEvent(QMouseEvent* event) {
    pressedStar = event->button() == Qt::LeftButton ? starAt(event->position().toPoint()) : QModelIndex();
    if (pressedStar.isValid()) return;
    QListView::mousePressEvent(event);
    // One that stops the list's movement isn't a tap.
    const auto moving = QScroller::scroller(viewport())->state();
    const bool finger = event->source() != Qt::MouseEventNotSynthesized && moving != QScroller::Dragging && moving != QScroller::Scrolling;
    tapPlace = event->position().toPoint();
    tapped = finger ? indexAt(tapPlace) : QModelIndex();
    if (tapped.isValid()) hold.start();
}

/** Two quick clicks on a star don't open the game. */
void GameGrid::mouseDoubleClickEvent(QMouseEvent* event) {
    pressedStar = event->button() == Qt::LeftButton ? starAt(event->position().toPoint()) : QModelIndex();
    if (!pressedStar.isValid()) QListView::mouseDoubleClickEvent(event);
}

void GameGrid::mouseReleaseEvent(QMouseEvent* event) {
    if (!pressedStar.isValid()) {
        hold.stop();
        const QModelIndex game = std::exchange(tapped, {});
        QListView::mouseReleaseEvent(event);
        if (game.isValid() && indexAt(event->position().toPoint()) == game) emit activated(game);
        return;
    }
    const QModelIndex pressed = std::exchange(pressedStar, {});
    if (event->button() == Qt::LeftButton && starAt(event->position().toPoint()) == pressed) emit starClicked(pressed);
}

void GameGrid::mouseMoveEvent(QMouseEvent* event) {
    if (starAt(event->position().toPoint()).isValid()) viewport()->setCursor(Qt::PointingHandCursor);
    else viewport()->unsetCursor();
    if (!pressedStar.isValid()) QListView::mouseMoveEvent(event);
}

bool GameGrid::viewportEvent(QEvent* event) {
    if (event->type() == QEvent::ToolTip) {
        const auto* help = static_cast<QHelpEvent*>(event);
        if (const auto index = starAt(help->pos()); index.isValid()) {
            QToolTip::showText(help->globalPos(), index.data(GameModel::FavoriteRole).toBool() ? tl("Remove from favorites") : tl("Add to favorites"), viewport());
            return true;
        }
    }
    return QListView::viewportEvent(event);
}

const Game& GameDelegate::gameOf(const QModelIndex& index) {
    const auto* filter = static_cast<const QSortFilterProxyModel*>(index.model());
    return static_cast<const GameModel*>(filter->sourceModel())->game(filter->mapToSource(index).row());
}

QRect GameDelegate::coverArea(const QRect& item) const {
    if (list) return {item.left() + 2 * PADDING, item.top() + (item.height() - coverSize) / 2, coverSize, coverSize};
    return {item.left() + (item.width() - coverSize) / 2, item.top() + PADDING, coverSize, coverSize};
}

QRect GameDelegate::coverPlace(const QRect& area, const QPixmap& cover) const {
    if (cover.isNull()) return area.adjusted(area.width() / 10, area.height() / 10, -area.width() / 10, list ? -area.height() / 10 : 0);
    // In the grid, standing on the same line whatever their shape.
    const auto size = cover.size().scaled(area.size(), Qt::KeepAspectRatio);
    return {area.left() + (area.width() - size.width()) / 2, list ? area.top() + (area.height() - size.height()) / 2 : area.bottom() + 1 - size.height(), size.width(), size.height()};
}

QRect GameDelegate::starPlace(const QRect& item, const Game& game) const {
    if (list) return {item.right() - 3 * PADDING - LIST_STAR, item.center().y() - LIST_STAR / 2, LIST_STAR, LIST_STAR};
    const int side = std::clamp(coverSize / 6, 20, 34);
    const auto cover = coverPlace(coverArea(item), covers.get(game));
    return {cover.right() - side - 2, cover.top() + 3, side, side};
}

QSize GameDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex&) const {
    // As wide as the window: the view sees to it.
    if (list) return {200, std::max(coverSize, option.fontMetrics.height() * 3) + 2 * ROW_PADDING};
    return {coverSize + 2 * PADDING, coverSize + 2 * PADDING + 6 + option.fontMetrics.height() * 3};
}

void GameDelegate::paint(QPainter* painter, const QStyleOptionViewItem& given, const QModelIndex& index) const {
    const auto& game = gameOf(index);
    painter->save();
    painter->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);

    const auto cell = given.rect.adjusted(2, list ? 0 : 2, -2, list ? 0 : -2);
    const bool selected = given.state & QStyle::State_Selected, hovered = given.state & QStyle::State_MouseOver;
    auto option = given;
    if (selected) {
        // What's written over the accent.
        auto weaker = given.palette.color(QPalette::HighlightedText);
        option.palette.setColor(QPalette::Text, weaker);
        weaker.setAlphaF(0.75f);
        option.palette.setColor(QPalette::PlaceholderText, weaker);
    }
    const auto& palette = option.palette;
    if (selected || hovered) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(palette.color(selected ? QPalette::Highlight : QPalette::Midlight));
        painter->drawRoundedRect(cell, 8, 8);
    }

    if (list) {
        paintCover(*painter, option, coverArea(option.rect), game);
        paintRow(*painter, option, option.rect.adjusted(coverSize + 4 * PADDING, 0, -5 * PADDING - LIST_STAR, 0), game);
        paintStar(*painter, starPlace(option.rect, game), game.favorite, hovered);
        painter->restore();
        return;
    }
    const auto area = coverArea(option.rect);
    paintCover(*painter, option, area, game);
    paintStar(*painter, starPlace(option.rect, game), game.favorite, hovered);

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

void GameDelegate::paintCover(QPainter& painter, const QStyleOptionViewItem& option, const QRect& area, const Game& game) const {
    const auto& palette = option.palette;
    const auto cover = covers.get(game);
    if (const auto place = coverPlace(area, cover); !cover.isNull()) {
        QPainterPath shape;
        shape.addRoundedRect(place, 5, 5);
        painter.setClipPath(shape);
        painter.drawPixmap(place, cover);
        painter.setClipping(false);
    } else {
        painter.setPen(Qt::NoPen);
        painter.setBrush(palette.color(QPalette::AlternateBase));
        painter.drawRoundedRect(place, 6, 6);
        const int side = coverSize * 2 / 5;
        const QIcon icon(":/systems/" + systemGroup(*game.system) + ".png");
        painter.setOpacity(0.6);
        icon.paint(&painter, QRect(place.center().x() - side / 2, place.center().y() - side / 2, side, side));
        painter.setOpacity(1);
        if (covers.isDownloading(game)) {
            painter.setPen(palette.color(QPalette::PlaceholderText));
            painter.drawText(place.adjusted(4, 0, -4, -6), Qt::AlignBottom | Qt::AlignHCenter,
                              option.fontMetrics.elidedText(tl("Downloading..."), Qt::ElideRight, place.width() - 8));
        }
    }
}

/** Every game's; those that aren't favorites have it empty, and weaker until the pointer is on the game. */
void GameDelegate::paintStar(QPainter& painter, const QRect& place, bool favorite, bool hovered) const {
    const double ratio = painter.device()->devicePixelRatioF();
    const int pixels = int(std::lround(place.width() * ratio));
    if (pixels != starPixels) {
        // Once for each size: not for every game on each paint.
        const auto scaled = [pixels, ratio](const char* name) {
            auto star = QPixmap(name).scaled(pixels, pixels, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            star.setDevicePixelRatio(ratio);
            return star;
        };
        fullStar = scaled(":/icons/star.png");
        emptyStar = scaled(":/icons/star-empty.png");
        starPixels = pixels;
    }
    painter.setOpacity(favorite || hovered ? 1 : 0.85);
    painter.drawPixmap(place.topLeft(), favorite ? fullStar : emptyStar);
    painter.setOpacity(1);
}

/** The name with its system and developer; and on the other side, when it was played. */
void GameDelegate::paintRow(QPainter& painter, const QStyleOptionViewItem& option, const QRect& place, const Game& game) const {
    auto titleFont = option.font;
    titleFont.setPointSizeF(option.font.pointSizeF() * 1.25);
    titleFont.setBold(true);
    const QFontMetrics titleSize(titleFont);
    const int line = option.fontMetrics.height();

    const auto played = playedTexts(game);
    int playedWidth = 0;
    for (const auto& text : played) playedWidth = std::max(playedWidth, option.fontMetrics.horizontalAdvance(text));
    // The name matters more.
    if (playedWidth > place.width() / 3) playedWidth = 0;

    painter.setFont(titleFont);
    painter.setPen(option.palette.color(QPalette::Text));
    const int width = place.width() - (playedWidth > 0 ? playedWidth + 24 : 0);
    const int top = place.center().y() - (titleSize.height() + 3 + line) / 2;
    painter.drawText(QRect(place.left(), top, width, titleSize.height()), Qt::AlignLeft | Qt::AlignVCenter,
                     titleSize.elidedText(game.title, Qt::ElideRight, width));
    painter.setFont(option.font);
    painter.setPen(option.palette.color(QPalette::PlaceholderText));
    auto about = systemName(*game.system);
    if (!game.developer.isEmpty()) about += "  \u2022  " + game.developer;
    painter.drawText(QRect(place.left(), top + titleSize.height() + 3, width, line), Qt::AlignLeft | Qt::AlignVCenter,
                     option.fontMetrics.elidedText(about, Qt::ElideRight, width));
    if (playedWidth == 0) return;
    const int height = int(played.size()) * line + int(played.size() - 1) * 3;
    QRect row(place.right() - playedWidth, place.center().y() - height / 2, playedWidth + 1, line);
    for (const auto& text : played) {
        painter.drawText(row, Qt::AlignRight | Qt::AlignVCenter, text);
        row.translate(0, line + 3);
    }
}

constexpr int SIDEBAR_MARGIN = 10;

int SidebarDelegate::widthFor(const QStringList& names, const QFontMetrics& metrics, int iconSize) {
    int longest = 0;
    for (const auto& name : names) longest = std::max(longest, metrics.horizontalAdvance(name));
    // The rows' own margins to the edges of the list, and one more pixel for rounding.
    return longest + metrics.horizontalAdvance("999") + iconSize + 3 * SIDEBAR_MARGIN + 13;
}

void SidebarDelegate::paint(QPainter* painter, const QStyleOptionViewItem& given, const QModelIndex& index) const {
    const auto count = index.data(CountRole).toString();
    if (count.isEmpty()) return QStyledItemDelegate::paint(painter, given, index);
    auto option = given;
    initStyleOption(&option, index);
    constexpr int margin = SIDEBAR_MARGIN;
    const int room = option.rect.width() - option.decorationSize.width() - option.fontMetrics.horizontalAdvance(count) - 3 * margin;
    option.text = option.fontMetrics.elidedText(option.text, Qt::ElideRight, room);
    option.widget->style()->drawControl(QStyle::CE_ItemViewItem, &option, painter, option.widget);
    painter->save();
    painter->setPen(option.palette.color(option.state & QStyle::State_Selected ? QPalette::HighlightedText : QPalette::PlaceholderText));
    painter->drawText(option.rect.adjusted(margin, 0, -margin, 0), Qt::AlignRight | Qt::AlignVCenter, count);
    painter->restore();
}

} // namespace app
