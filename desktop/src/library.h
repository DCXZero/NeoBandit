// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QThread>

#include <atomic>
#include <memory>
#include <optional>
#include <vector>

#include "bios/bios.h"
#include "catalog/catalog.h"

namespace app {

struct Game {
    QString path;
    const lemuroid::catalog::GameSystem* system = nullptr;
    /** The file's name, which also names its saves. */
    QString fileName;
    /** The user's own name for it, or the usual one. */
    QString title;
    QString usualTitle;
    QString developer;
    /** What libretro's covers call it; empty: the usual title. */
    QString coverName;
    qint64 size = 0, modified = 0;

    bool favorite = false;
    /** Invalid: never. */
    QDateTime lastPlayed;
    qint64 secondsPlayed = 0;
    /** How acclaimed it is, 0 to 100. */
    std::optional<int> score;

    bool hasOwnName() const { return title != usualTitle; }
};

/**
 * The games in the user's folders, found with the same rules and database as on Android. Kept in
 * games.sqlite, which a scan can make again. Favorites, play time and own names are in a file of their own, by system
 * and file name: moving games to another folder, or taking a folder away for a while, doesn't lose them.
 */
class Library : public QObject {
    Q_OBJECT

public:
    /** [playedFile]: favorites and play time. [database]: the game database that comes with the app. */
    Library(QString file, QString playedFile, QString database, QString biosFolder);
    ~Library() override;

    const std::vector<Game>& games() const { return list; }

    /** Looks for new, changed and missing games, on another thread. Those it knows are read again when the app brings a new game database. */
    void scan(const QStringList& folders);
    bool scanning() const { return worker != nullptr; }

    void setFavorite(const QString& path, bool favorite);
    /** Empty: the usual one. */
    void setName(const QString& path, const QString& name);
    void addPlayTime(const QString& path, qint64 seconds);
    void setPlayed(const QString& path);
    /** Every file the game is made of, itself first: a disc game has several. */
    QStringList filesOf(const QString& path) const;
    /** The game's files are gone: it leaves the library. */
    void forget(const QString& path);
    const Game* find(const QString& path) const;
    /** Null: none was. */
    const Game* lastPlayed() const;
    /** The system (its database name) of these file names, without extensions, in the game database. From any thread. */
    QHash<QString, QString> systemsOf(const QSet<QString>& names) const;

signals:
    void changed();
    /** Only this game, now a favorite or no longer one. */
    void favoriteChanged(int row);
    /** [found]: games. [done] of [all] the files are looked at; [all]: 0 until it's known. */
    void scanProgress(int found, int done, int all);
    /** [problem]: a folder that couldn't be read, or empty. */
    void scanFinished(const QString& problem);

private:
    void load();
    void loadPlayed();
    void savePlayed(const Game& game);
    void sort();
    void runScan(const QStringList& folders);
    void copyBios(const QString& path, const lemuroid::bios::Match& match) const;
    void sortBios() const;
    QString lookForGames(const QStringList& folders);

    const QString file, playedFile, database, biosFolder;
    /** By system and file name, those that aren't in the library now too. */
    QJsonObject played;
    std::vector<Game> list;
    std::unique_ptr<QThread> worker;
    std::atomic<bool> cancelled { false };
    QStringList nextFolders;
    bool scanAgain = false;
};

} // namespace app
