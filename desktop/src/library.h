// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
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
#include <vector>

#include "catalog/catalog.h"

namespace app {

struct Game {
    QString path;
    const lemuroid::catalog::GameSystem* system = nullptr;
    /** The file's name, which also names its saves. */
    QString fileName;
    QString title;
    QString developer;
    /** What libretro's covers call it; empty: the title. */
    QString coverName;
    qint64 size = 0, modified = 0;

    bool favorite = false;
    /** Invalid: never. */
    QDateTime lastPlayed;
    qint64 secondsPlayed = 0;
};

/**
 * The games in the user's folders, found with the same rules and database as on Android. Kept in
 * library.sqlite, which a scan can make again. Favorites and play time are in a file of their own, by system
 * and file name: moving games to another folder, or taking a folder away for a while, doesn't lose them.
 */
class Library : public QObject {
    Q_OBJECT

public:
    /** [playedFile]: favorites and play time. [database]: the game database that comes with the app. */
    Library(QString file, QString playedFile, QString database, QString biosFolder);
    ~Library() override;

    const std::vector<Game>& games() const { return list; }

    /** Looks for new, changed and missing games, on another thread. [everything]: reads the games it knows again too. */
    void scan(const QStringList& folders, bool everything = false);
    bool scanning() const { return worker != nullptr; }

    void setFavorite(const QString& path, bool favorite);
    void addPlayTime(const QString& path, qint64 seconds);
    void setPlayed(const QString& path);
    const Game* find(const QString& path) const;
    /** Null: none was. */
    const Game* lastPlayed() const;
    /** The system (its database name) of these file names, without extensions, in the game database. From any thread. */
    QHash<QString, QString> systemsOf(const QSet<QString>& names) const;

signals:
    void changed();
    void scanProgress(int found);
    /** [problem]: a folder that couldn't be read, or empty. */
    void scanFinished(const QString& problem);

private:
    void load();
    void loadPlayed();
    void savePlayed(const Game& game);
    void runScan(const QStringList& folders, bool everything);
    QString lookForGames(const QStringList& folders, bool everything);

    const QString file, playedFile, database, biosFolder;
    /** By system and file name, those that aren't in the library now too. */
    QJsonObject played;
    std::vector<Game> list;
    std::unique_ptr<QThread> worker;
    std::atomic<bool> cancelled { false };
    QStringList nextFolders;
    bool scanAgain = false, nextEverything = false;
};

} // namespace app
