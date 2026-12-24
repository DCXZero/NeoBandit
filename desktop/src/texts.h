// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QHash>
#include <QString>

#include <string>
#include <vector>

#include "catalog/catalog.h"

namespace app {

/** The catalog's texts, from the Android app's own files. Empty if it isn't there. */
QString text(const std::string& id);
/** The language's, by the English ones. */
QHash<QString, QString> translatedTexts();

QString systemName(const lemuroid::catalog::GameSystem& system);

/** The systems (their database names) whose states can be synced: only the heavy ones, or only the others. */
QStringList systemsWithStates(bool heavy);

/**
 * Systems shown as one: both arcade ones, and Sega CD with the Genesis (as on Android). Also the name
 * of the icon.
 */
QString systemGroup(const lemuroid::catalog::GameSystem& system);
QString groupName(const QString& group);

/** The console's whole name, with the one it had elsewhere: "Sega Genesis / Mega Drive". */
QString fullSystemName(const lemuroid::catalog::GameSystem& system);
/** The core's, as its authors write it. */
QString coreTitle(const lemuroid::catalog::GameSystem& system);

/** The systems for people to look through: by maker, the best known first, and each one's consoles before its handhelds. */
struct Maker {
    /** In English. */
    const char* name;
    std::vector<const lemuroid::catalog::GameSystem*> systems;
};
const std::vector<Maker>& systemsByMaker();

} // namespace app
