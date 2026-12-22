// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QString>

#include <string>
#include <vector>

#include "catalog/catalog.h"

namespace app {

/** The catalog's texts, from the Android app's own files. Empty if it isn't there. */
QString text(const std::string& id);

QString systemName(const lemuroid::catalog::GameSystem& system);

/**
 * Systems shown as one: both arcade ones, and Sega CD with the Genesis (as on Android). Also the name
 * of the icon.
 */
QString systemGroup(const lemuroid::catalog::GameSystem& system);
QString groupName(const QString& group);

/** The systems for people to look through: by maker, the best known first, and each one's consoles before its handhelds. */
struct Maker {
    const char* name;
    std::vector<const lemuroid::catalog::GameSystem*> systems;
};
const std::vector<Maker>& systemsByMaker();

} // namespace app
