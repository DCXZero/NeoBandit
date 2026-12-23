// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "coversimport.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>

#include "artwork.h"
#include "catalog/catalog.h"

namespace catalog = lemuroid::catalog;

namespace app {

namespace {

/** Null: a system the app doesn't run. */
const catalog::GameSystem* systemOf(const QString& retroArchName) {
    // MAME 2003-Plus' games are in the folder of all of MAME.
    if (retroArchName == "MAME") return catalog::findSystemByDbName("mame2003plus");
    for (const auto& system : catalog::allSystems()) if (retroArchName == QString::fromStdString(system.libretroFullName)) return &system;
    return nullptr;
}

QStringList foldersIn(const QString& folder) { return QDir(folder).entryList(QDir::Dirs | QDir::NoDotAndDotDot); }

} // namespace

CoversImport importRetroArchCovers(const QString& source, const QString& covers, const std::atomic<bool>& cancelled) {
    CoversImport result;
    const auto inside = source + "/thumbnails";
    const auto thumbnails = QFileInfo(inside).isDir() ? inside : source;
    for (const auto& console : foldersIn(thumbnails)) {
        const auto* system = systemOf(console);
        if (system == nullptr) continue;
        for (const auto& kind : artworks()) {
            const QDir from(thumbnails + '/' + console + '/' + kind.onlineFolder);
            if (!from.exists()) continue;
            result.found = true;
            const QDir to(covers + '/' + QString::fromStdString(system->folder) + '/' + kind.folder);
            // Without the extension: a game has one picture of each kind.
            QSet<QString> existing;
            for (const auto& file : to.entryInfoList(QDir::Files)) existing.insert(file.completeBaseName().toLower());
            for (const auto& file : from.entryInfoList({"*.png", "*.jpg"}, QDir::Files)) {
                if (cancelled) return result;
                const auto name = file.completeBaseName();
                if (existing.contains(name.toLower())) {
                    result.kept++;
                    continue;
                }
                to.mkpath(".");
                if (QFile::copy(file.absoluteFilePath(), to.filePath(name + '.' + file.suffix().toLower()))) {
                    existing.insert(name.toLower());
                    result.copied++;
                } else {
                    result.failed++;
                }
            }
        }
    }
    return result;
}

QString retroArchThumbnails() {
#ifdef _WIN32
    // The installer's and the zip's, and the older installer's.
    const QStringList places = {"C:/RetroArch-Win64", "C:/RetroArch", qEnvironmentVariable("APPDATA") + "/RetroArch",
                                "C:/Program Files (x86)/Steam/steamapps/common/RetroArch"};
#else
    const auto home = QDir::homePath();
    const QStringList places = {home + "/.config/retroarch", home + "/.var/app/org.libretro.RetroArch/config/retroarch",
                                home + "/.local/share/Steam/steamapps/common/RetroArch"};
#endif
    for (const auto& place : places) if (QFileInfo(place + "/thumbnails").isDir()) return QDir::cleanPath(QDir::fromNativeSeparators(place)) + "/thumbnails";
    return {};
}

} // namespace app
