// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "catalog/catalog.h"
#include "cheats/cheats.h"
#include "datafolder.h"
#include "gamefile.h"
#include "library.h"

class QNetworkAccessManager;
class QThread;

namespace app {

using CheatList = std::vector<lemuroid::cheats::Cheat>;

/**
 * A game's cheats, in cheats/<system>/<game>.cht as on Android: the user's, and libretro's, downloaded
 * from its database the first time they're asked for.
 */
class CheatStore : public QObject {
    Q_OBJECT

public:
    /** [title]: what the library calls the game; [otherNames]: more names it may have in the database. */
    CheatStore(const DataFolder& data, const lemuroid::catalog::GameSystem& system, const QString& title,
               const QStringList& otherNames, QObject* parent = nullptr, QNetworkAccessManager* sharedNetwork = nullptr);

    const CheatList& cheats() const { return list; }
    /** The database has cheats for this game. */
    bool inDatabase() const { return !sources.isEmpty(); }
    /** Reads the file, or downloads it. loaded() or failed() come later, or at once. */
    void load();
    /** Keeps the new list; false: it couldn't be written. */
    bool change(CheatList cheats);
    /** Downloads the database's again: restored() tells how many came back. */
    void restore();
    QString fileName() const;
    /** They were downloaded, or made by the user. */
    bool hasFile() const;

signals:
    void loaded();
    void failed(const QString& problem);
    void restored(int count);

private:
    void download(std::function<void(CheatList)> done);
    void next(int index, std::vector<CheatList> files, std::function<void(CheatList)> done);

    const DataFolder& data;
    const lemuroid::catalog::GameSystem& system;
    const QString title;
    QStringList sources;
    CheatList list;
    /** The list was read once: what changed since is newer, saved or not. */
    bool known = false;
    bool downloading = false;
    QNetworkAccessManager* network;
};

/**
 * Gets the game's file from FBNeo's own cheats, if it isn't there yet: the core reads it when the game
 * starts, and offers each cheat as an option. Waits for it, some seconds at most; for any thread. False: there was no connection.
 * [asked]: also a game that had none the last time.
 */
bool getFbneoCheats(const std::string& fileName, const DataFolder& data, bool asked = false);

/** The cheats of every game in the library that doesn't have them yet. */
class CheatDownloads : public QObject {
    Q_OBJECT

public:
    explicit CheatDownloads(const DataFolder& data, QObject* parent = nullptr);
    ~CheatDownloads() override;
    /** Does nothing if it's already at it. */
    void start(const std::vector<Game>& games);

signals:
    void progress(int done, int all);
    /** [failed]: it gave up, without a connection. */
    void finished(bool failed);

private:
    void next();
    void ended(bool failed, int ofRound);

    const DataFolder& data;
    QNetworkAccessManager* network;
    std::vector<Game> waiting;
    /** FBNeo's, one after another on a thread of their own. */
    std::vector<std::string> arcade;
    std::unique_ptr<QThread> worker;
    int done = 0, all = 0, failures = 0;
    /** What was still on its way when it gave up isn't for the next time. */
    int round = 0;
};

} // namespace app
