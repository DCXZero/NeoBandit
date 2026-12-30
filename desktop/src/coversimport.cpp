// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "coversimport.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>

#include <vector>

#include "artwork.h"
#include "catalog/catalog.h"

namespace catalog = lemuroid::catalog;

namespace app {

namespace {

/** Files. */
constexpr int PROGRESS_EACH = 20;

/** Null: a system the app doesn't run. */
const catalog::GameSystem* systemOf(const QString& retroArchName) {
    // MAME 2003-Plus' games are in the folder of all of MAME.
    if (retroArchName == "MAME") return catalog::findSystemByDbName("mame2003plus");
    for (const auto& system : catalog::allSystems()) if (retroArchName == QString::fromStdString(system.libretroFullName)) return &system;
    return nullptr;
}

QStringList foldersIn(const QString& folder) { return QDir(folder).entryList(QDir::Dirs | QDir::NoDotAndDotDot); }

} // namespace

CoversImport importRetroArchCovers(const QString& source, const QString& covers, const std::atomic<bool>& cancelled, const std::function<void(int done, int all)>& progress) {
    struct Folder {
        QFileInfoList files;
        QDir to;
    };
    CoversImport result;
    std::vector<Folder> folders;
    int all = 0, done = 0;
    const auto inside = source + "/thumbnails";
    const auto thumbnails = QFileInfo(inside).isDir() ? inside : source;
    for (const auto& console : foldersIn(thumbnails)) {
        const auto* system = systemOf(console);
        if (system == nullptr) continue;
        for (const auto& kind : artworks()) {
            if (cancelled) return result;
            const QDir from(thumbnails + '/' + console + '/' + kind.onlineFolder);
            if (!from.exists()) continue;
            result.found = true;
            folders.push_back({from.entryInfoList({"*.png", "*.jpg"}, QDir::Files), QDir(covers + '/' + QString::fromStdString(system->folder) + '/' + kind.folder)});
            all += int(folders.back().files.size());
        }
    }
    for (const auto& [files, to] : folders) {
        // Without the extension: a game has one picture of each kind.
        QSet<QString> existing;
        for (const auto& file : to.entryInfoList(QDir::Files)) existing.insert(file.completeBaseName().toLower());
        for (const auto& file : files) {
            if (cancelled) return result;
            if (progress && done % PROGRESS_EACH == 0) progress(done, all);
            done++;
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
    return result;
}

QString retroArchFolder(const QStringList& with) {
#ifdef _WIN32
    // The installer's and the zip's, and the older installer's.
    const QStringList places = {"C:/RetroArch-Win64", "C:/RetroArch", qEnvironmentVariable("APPDATA") + "/RetroArch",
                                "C:/Program Files (x86)/Steam/steamapps/common/RetroArch"};
#else
    const auto home = QDir::homePath();
    const QStringList places = {home + "/.config/retroarch", home + "/.var/app/org.libretro.RetroArch/config/retroarch",
                                home + "/.local/share/Steam/steamapps/common/RetroArch"};
#endif
    for (const auto& place : places) {
        const QDir folder(place);
        if (std::ranges::any_of(with, [&](const QString& name) { return folder.exists(name) && !QDir(folder.filePath(name)).isEmpty(); })) return QDir::cleanPath(QDir::fromNativeSeparators(place));
    }
    return {};
}

QString retroArchThumbnails() {
    const auto folder = retroArchFolder({"thumbnails"});
    return folder.isEmpty() ? folder : folder + "/thumbnails";
}

} // namespace app
