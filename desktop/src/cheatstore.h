// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <optional>
#include <vector>

#include "catalog/catalog.h"
#include "cheats/cheats.h"
#include "datafolder.h"
#include "gamefile.h"

class QNetworkAccessManager;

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
               const QStringList& otherNames, QObject* parent = nullptr);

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
 * starts, and offers each cheat as an option. Waits for it, some seconds at most; for any thread.
 */
void getFbneoCheats(const GameFile& game, const DataFolder& data);

} // namespace app
