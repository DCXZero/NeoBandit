// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "savesimport.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QSet>

#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <system_error>

#include "catalog/catalog.h"
#include "platform_sdl.h"
#include "saves/importnames.h"
#include "saves/saves.h"
#include "saves/statefiles.h"
#include "util/files.h"
#include "util/zip.h"

namespace saves = lemuroid::saves;
namespace files = lemuroid::files;

namespace app {

namespace {

struct Source {
    std::string name, folder;
    qint64 modified = 0;
    bool state = false;
    std::function<std::optional<std::vector<uint8_t>>()> read;
};

void collect(const QString& folder, int depth, int& left, std::vector<Source>& sources) {
    const auto children = QDir(folder).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const auto& child : children) {
        if (--left < 0) return;
        if (child.isDir()) {
            if (depth < saves::IMPORT_DEPTH) collect(child.absoluteFilePath(), depth + 1, left, sources);
            continue;
        }
        const auto name = child.fileName().toStdString();
        const auto kind = saves::importKind(name);
        if (!kind) continue;
        sources.push_back({name, QDir(folder).dirName().toStdString(), child.lastModified().toMSecsSinceEpoch(), *kind == saves::ImportKind::State,
                           [path = child.absoluteFilePath().toStdString()] { return readFile(path); }});
    }
}

std::vector<Source> fromFolder(const QString& folder) {
    std::vector<Source> sources;
    int left = saves::IMPORT_ENTRIES;
    bool main = false;
    for (const auto& child : QDir(folder).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        // An emulator's main folder: only its saves and states.
        if (!saves::isSavesFolder(child.fileName().toStdString())) continue;
        main = true;
        left = saves::IMPORT_ENTRIES;
        collect(child.absoluteFilePath(), 1, left, sources);
    }
    if (!main) collect(folder, 0, left, sources);
    return sources;
}

std::vector<Source> fromZip(const std::string& zip, const std::string& cache) {
    std::vector<Source> sources;
    const auto entries = lemuroid::zip::list(zip);
    if (!entries) return sources;
    for (const auto& entry : *entries) {
        if (entry.isFolder()) continue;
        const auto slash = entry.name.find_last_of("/\\");
        const auto name = entry.name.substr(slash + 1);
        const auto kind = saves::importKind(name);
        if (!kind) continue;
        const auto path = slash == std::string::npos ? std::string() : entry.name.substr(0, slash);
        sources.push_back({name, path.substr(path.find_last_of("/\\") + 1), 0, *kind == saves::ImportKind::State, [zip, entry, cache] {
            const auto unpacked = files::join(cache, "save");
            auto bytes = lemuroid::zip::extract(zip, entry, unpacked) ? readFile(unpacked) : std::nullopt;
            files::remove(unpacked);
            return bytes;
        }});
    }
    return sources;
}

std::string freeBackup(const std::string& path) {
    for (int i = 1;; i++) if (auto name = path + ".backup" + std::to_string(i); !files::exists(name)) return name;
}

/** Moves the file out of the way, if it's there. */
void setAside(const std::string& path) {
    if (!files::exists(path)) return;
    std::error_code error;
    std::filesystem::rename(files::pathOf(path), files::pathOf(freeBackup(path)), error);
}

} // namespace

ImportResult importSaves(const QString& source, const DataFolder& data, const Library& library, const std::vector<Game>& games) {
    ImportResult result;
    const bool zip = QFileInfo(source).isFile();
    const auto sources = zip ? fromZip(source.toStdString(), data.newCache()) : fromFolder(source);

    std::vector<saves::SaveMatcher::Game> known;
    for (const auto& game : games) known.push_back({game.fileName.toStdString(), game.title.toStdString(), game.system->folder});
    const saves::SaveMatcher matcher(std::move(known));
    // Folder names and ROM extensions first; the game database only for what's left.
    QSet<QString> unplaced;
    for (const auto& file : sources) if (!saves::importSystem(file.folder, file.name)) unplaced.insert(QString::fromStdString(saves::importStem(file.name)));
    const auto systems = library.systemsOf(unplaced);

    /** What this import wrote, and the date of each: two files can end with one name (Game.srm and Game.sav). */
    std::map<std::string, qint64> written;
    for (const auto& file : sources) {
        const auto stem = saves::importStem(file.name);
        auto system = saves::importSystem(file.folder, file.name);
        if (!system) {
            const auto* found = lemuroid::catalog::findSystemByDbName(systems.value(QString::fromStdString(stem)).toStdString());
            if (found != nullptr) system = found->folder;
        }
        const auto* game = matcher.find(stem, system);
        if (game != nullptr) system = game->system;
        if (!system) {
            logLine("Import: no console for " + file.name);
            result.unknown++;
            continue;
        }
        const auto name = saves::importedName(file.name, game != nullptr ? game->romFileName : std::string());
        const auto path = files::join(file.state ? data.states(*system) : data.saves(*system), name);
        const auto before = written.find(path);
        if (before != written.end() && before->second >= file.modified) {
            result.skipped++;
            continue;
        }
        auto bytes = file.read();
        const bool info = files::lowercase(file.name).ends_with(".metadata");
        if (bytes && file.state && !info) {
            // Kept as the app's own states are.
            const auto state = lemuroid::statefiles::decode(bytes->data(), bytes->size());
            if (state && !state->empty()) bytes = lemuroid::statefiles::encodeRzip(state->data(), state->size());
            else bytes.reset();
        } else if (bytes && !file.state && *system == "gba" && bytes->size() > saves::GBA_SAVE_SIZE) {
            bytes->resize(saves::GBA_SAVE_SIZE);
        }
        if (!bytes || bytes->empty()) {
            logLine("Import: can't be used: " + file.name);
            result.skipped++;
            continue;
        }
        if (before == written.end() && files::exists(path)) {
            // A copy: if the new one can't be written, everything stays as it was.
            std::error_code error;
            std::filesystem::copy_file(files::pathOf(path), files::pathOf(freeBackup(path)), error);
            if (error) {
                result.failed = true;
                break;
            }
        }
        if (!writeFile(path, bytes->data(), bytes->size())) {
            result.failed = true;
            break;
        }
        if (before == written.end()) {
            // The state it replaces keeps its information, unless this import brings the new one's.
            if (file.state && !info && !written.contains(path + ".metadata")) setAside(path + ".metadata");
            if (!file.state) {
                // The autosave has the old save inside, and would bring it back.
                const auto automatic = files::join(data.states(*system), saves::romStem(name) + ".state.auto");
                if (!written.contains(automatic)) {
                    setAside(automatic);
                    setAside(automatic + ".metadata");
                }
            }
        }
        written[path] = file.modified;
        if (file.state && !info) result.states++;
        else if (!file.state) result.saves++;
        logLine("Import: " + file.name + " -> " + *system + "/" + name);
    }
    return result;
}

} // namespace app
