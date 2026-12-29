// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "gamefile.h"

#include <QUtf8StringView>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <stdexcept>

#include "library/patches.h"
#include "platform_sdl.h"
#include "saves/saves.h"
#include "scanner/serialscanner.h"
#include "translate.h"
#include "util/files.h"
#include "util/zip.h"

namespace fs = std::filesystem;
using lemuroid::catalog::GameSystem;
using lemuroid::files::lowercase;
using lemuroid::files::pathOf;

namespace app {

namespace {

std::string utf8(const fs::path& path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

std::string extensionOf(const std::string& name) {
    const auto dot = name.rfind('.');
    return dot == std::string::npos ? "" : lowercase(name.substr(dot + 1));
}

bool contains(const std::vector<std::string>& list, const std::string& value) {
    return std::find(list.begin(), list.end(), value) != list.end();
}

bool opens(const GameSystem& system, const std::string& extension) {
    return contains(system.extensions(), extension) || contains(system.uniqueExtensions, extension);
}

/** The system a folder above the game is named after, the closest one first. */
const GameSystem* systemFromFolders(const fs::path& path) {
    auto folder = path.parent_path();
    for (int level = 0; level < 4 && folder.has_filename(); level++, folder = folder.parent_path()) {
        const auto name = lowercase(utf8(folder.filename()));
        for (const auto* system : lemuroid::catalog::visibleSystems()) {
            if (name == lowercase(system->folder) || name == lowercase(system->romFolder) || name == lowercase(system->dbName)) {
                return system;
            }
        }
    }
    return nullptr;
}

std::vector<uint8_t> startOf(const fs::path& path, size_t size) {
    std::vector<uint8_t> head(size);
    if (size == 0) return head;
    std::ifstream file(path, std::ios::binary);
    file.read(reinterpret_cast<char*>(head.data()), std::streamsize(size));
    head.resize(size_t(file.gcount()));
    return head;
}

const GameSystem* systemFromHeader(const std::string& name, const std::vector<uint8_t>& head) {
    const auto info = lemuroid::scanner::extractInfo(name, head.data(), head.size());
    return info.systemId ? lemuroid::catalog::findSystemByDbName(*info.systemId) : nullptr;
}

bool isUtf8(const std::string& text) { return QUtf8StringView(text.data(), qsizetype(text.size())).isValidUtf8(); }

/** The name of a zip's file, as one that can be written: old zips have other alphabets, and any sign. */
std::string safeName(const std::string& entryName) {
    auto name = entryName.substr(entryName.find_last_of("/\\") + 1);
    const bool readable = isUtf8(name);
    for (auto& letter : name) {
        const auto code = static_cast<unsigned char>(letter);
        if (code < 0x20 || (code >= 0x80 && !readable) || std::string_view("<>:\"|?*").find(letter) != std::string_view::npos) letter = '_';
    }
    return name;
}

/** Of the disc of a .cue: the headers of its tracks tell it, the .cue doesn't. */
const GameSystem* systemFromTracks(const fs::path& cue) {
    std::ifstream file(cue);
    std::string line;
    constexpr int MOST_LINES = 1000;
    for (int i = 0; i < MOST_LINES && std::getline(file, line); i++) {
        // FILE "name.bin" BINARY, or without quotes.
        const auto word = lowercase(line).find("file ");
        if (word == std::string::npos) continue;
        auto start = line.find('"'), end = line.rfind('"');
        if (start == std::string::npos) {
            start = word + 4;
            end = line.rfind(' ');
        }
        if (end <= start) continue;
        const auto name = line.substr(start + 1, end - start - 1);
        if (!isUtf8(name)) continue;
        const auto track = cue.parent_path() / pathOf(name);
        std::error_code error;
        if (!fs::is_regular_file(track, error)) continue;
        const auto head = startOf(track, lemuroid::scanner::bytesNeeded(name));
        if (const auto* system = systemFromHeader(name, head)) return system;
        if (lemuroid::scanner::isDreamcastTrack(head.data(), head.size())) return lemuroid::catalog::findSystemByDbName("dreamcast");
    }
    return nullptr;
}

/**
 * A zip's game, for systems whose cores don't open zips themselves (arcade and DOS do): the only entry
 * that is a game, or the biggest.
 */
const lemuroid::zip::Entry* gameIn(const std::vector<lemuroid::zip::Entry>& entries, const GameSystem* known) {
    const lemuroid::zip::Entry* best = nullptr;
    for (const auto& entry : entries) {
        if (entry.isFolder()) continue;
        const auto extension = extensionOf(entry.name);
        const bool isGame = known != nullptr ? opens(*known, extension)
                : lemuroid::catalog::findByUniqueExtension(extension) != nullptr;
        if (isGame && (best == nullptr || entry.size > best->size)) best = &entry;
    }
    return best;
}

/** The patch next to the game, with the name of its file (which can be a zip) or of the game inside. */
fs::path patchOf(const fs::path& file, const GameFile& game) {
    for (const auto& name : {game.fileName, utf8(pathOf(game.path).filename())}) {
        for (const auto& patch : lemuroid::patches::patchNames(name)) {
            std::error_code error;
            if (const auto path = file.parent_path() / pathOf(patch); fs::is_regular_file(path, error)) return path;
        }
    }
    return {};
}

/** ROM hacks and translations: the core opens a patched copy. The game's file never changes. */
void applyPatch(GameFile& game, const fs::path& file, const DataFolder& data) {
    using lemuroid::patches::Result;
    const auto name = utf8(pathOf(game.path).filename());
    if (!lemuroid::patches::canPatch(name)) return;
    const auto patch = patchOf(file, game);
    if (patch.empty()) return;
    const auto patchName = utf8(patch.filename());
    auto result = Result::WrongGame;
    std::error_code error;
    try {
        const auto size = fs::file_size(pathOf(game.path), error);
        auto contents = !error && size <= lemuroid::patches::MAX_SIZE ? readFile(game.path) : std::nullopt;
        const auto changes = readFile(utf8(patch));
        if (contents && changes) result = lemuroid::patches::applyPatch(*contents, *changes);
        if (result == Result::Applied) {
            // Not where a game from a zip is: it has the same name.
            const auto target = lemuroid::files::join(data.newCache(), name);
            if (!writeFile(target, contents->data(), contents->size())) throw std::runtime_error("no room for the patched copy");
            game.path = target;
        }
    } catch (const std::exception& problem) {
        // Also out of memory: it needs the game twice.
        logLine("Patch: " + std::string(problem.what()));
        result = Result::Damaged;
    }
    const bool usable = result == Result::Applied || result == Result::AlreadyApplied;
    logLine("Patch: " + patchName + (result == Result::Applied ? "" : usable ? " (the game already has it)" : result == Result::WrongGame ? " is for another game" : " is damaged"));
    if (!usable) game.unusablePatch = patchName;
}

} // namespace

std::string GameFile::title() const { return lemuroid::saves::romStem(fileName); }

std::string coreFileName(const lemuroid::catalog::Core& core) {
    auto name = core.coreName;
    // Android's build of it; desktops have one for all graphics drivers.
    const std::string gles = "_gles3";
    if (name.ends_with(gles)) name.resize(name.size() - gles.size());
#ifdef _WIN32
    return name + "_libretro.dll";
#else
    return name + "_libretro.so";
#endif
}

std::vector<std::string> gameExtensions() {
    auto extensions = lemuroid::catalog::supportedExtensions();
    if (!contains(extensions, "zip")) extensions.emplace_back("zip");
    return extensions;
}

std::optional<GameFile> openGameFile(const std::string& path, const DataFolder& data, const AskSystem& ask, const GameSystem* known) {
    const auto file = pathOf(path);
    std::error_code error;
    if (!fs::is_regular_file(file, error)) throw std::runtime_error(tls("This file can't be opened:") + '\n' + path);

    GameFile game;
    game.fileName = utf8(file.filename());
    game.path = path;
    auto extension = extensionOf(game.fileName);
    const GameSystem* system = known != nullptr ? known : systemFromFolders(file);

    if (extension == "zip" && (system == nullptr || !opens(*system, "zip"))) {
        const auto entries = lemuroid::zip::list(path);
        if (!entries) throw std::runtime_error(tls("This zip is damaged:") + '\n' + game.fileName);
        if (const auto* entry = gameIn(*entries, system)) {
            // Only its name: a zip can't choose where its files go.
            const auto name = safeName(entry->name);
            const auto target = lemuroid::files::join(data.newCache(), name);
            if (!lemuroid::zip::extract(path, *entry, target)) {
                throw std::runtime_error(tls("The game couldn't be taken out of this zip:") + '\n' + game.fileName);
            }
            game.path = target;
            extension = extensionOf(name);
        }
    }

    if (system != nullptr && !opens(*system, extension)) system = nullptr;
    if (system == nullptr) system = lemuroid::catalog::findByUniqueExtension(extension);
    if (system == nullptr) {
        const auto name = utf8(pathOf(game.path).filename());
        system = extension == "cue" ? systemFromTracks(pathOf(game.path)) : systemFromHeader(name, startOf(pathOf(game.path), lemuroid::scanner::bytesNeeded(name)));
    }
    if (system == nullptr) {
        std::vector<const GameSystem*> candidates;
        for (const auto* candidate : lemuroid::catalog::visibleSystems()) {
            if (opens(*candidate, extension)) candidates.push_back(candidate);
        }
        if (candidates.empty()) throw std::runtime_error(tls("This isn't a game NeoBandit can open:") + '\n' + game.fileName);
        system = candidates.size() == 1 ? candidates.front() : ask(game.fileName, candidates);
        if (system == nullptr) return std::nullopt;
    }

    game.system = system;
    game.config = &system->cores.front();
    game.core = lemuroid::catalog::findCore(game.config->coreId);
    if (game.core == nullptr) throw std::runtime_error(tl("No core for %1").arg(QString::fromStdString(system->libretroFullName)).toStdString());
    applyPatch(game, file, data);
    return game;
}

} // namespace app
