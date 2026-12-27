// SPDX-License-Identifier: GPL-3.0-or-later
#include "importnames.h"

#include <algorithm>
#include <array>
#include <map>
#include <utility>

#include "catalog/catalog.h"
#include "saves/saves.h"
#include "util/files.h"

namespace lemuroid::saves {

namespace {

constexpr size_t SHORTEST_MATCH = 4;
constexpr const char* METADATA = ".metadata";

/** Folders named after cores with a single console: RetroArch's, and Lemuroid's states/<core>. */
const std::map<std::string, std::string>& coreFolders() {
    static const std::map<std::string, std::string> folders = {
        {"fceumm", "nes"}, {"nestopia", "nes"}, {"snes9x", "snes"}, {"mgba", "gba"}, {"pcsx-rearmed", "psx"}, {"pcsx_rearmed", "psx"},
        {"mupen64plus-next", "n64"}, {"mupen64plus_next_gles3", "n64"}, {"ppsspp", "psp"}, {"melonds", "nds"}, {"melonds ds", "nds"},
        {"melondsds", "nds"}, {"desmume", "nds"}, {"finalburn neo", "fbneo"}, {"fbneo", "fbneo"}, {"mame 2003-plus", "mame"},
        {"mame2003_plus", "mame"}, {"stella", "atari2600"}, {"prosystem", "atari7800"}, {"handy", "atarilynx"},
        {"beetle pce fast", "pcengine"}, {"mednafen_pce_fast", "pcengine"}, {"dosbox-pure", "dos"}, {"dosbox_pure", "dos"},
        {"citra", "n3ds"}, {"azahar", "n3ds"}, {"a5200", "atari5200"}, {"flycast", "dreamcast"}, {"neocd", "neogeocd"},
        {"beetle vb", "virtualboy"}, {"mednafen_vb", "virtualboy"}, {"pokemini", "pokemini"}, {"vecx", "vectrex"},
        {"gearcoleco", "colecovision"}, {"freeintv", "intellivision"},
    };
    return folders;
}

bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isWord(char c) { return isDigit(c) || (c >= 'a' && c <= 'z') || c == '_'; }

/** "slot3". */
bool isSlot(const std::string& ending) { return ending.size() == 5 && ending.starts_with("slot") && isDigit(ending[4]); }

/** "state", "state12". */
bool isState(const std::string& ending) {
    return ending.starts_with("state") && std::all_of(ending.begin() + 5, ending.end(), isDigit);
}

/** What comes after the last dot, in lowercase, and the text before it. */
std::pair<std::string, std::string> splitEnding(const std::string& name) {
    const auto dot = name.rfind('.');
    if (dot == std::string::npos) return {name, ""};
    return {name.substr(0, dot), files::lowercase(name.substr(dot + 1))};
}

std::string withoutMetadata(const std::string& name) {
    return files::lowercase(name).ends_with(METADATA) ? name.substr(0, name.size() - std::string(METADATA).size()) : name;
}

/**
 * Lemuroid's own names to RetroArch's: "Game.gba.slot1" -> "Game.state1", "Game.gba.state" -> "Game.state.auto".
 * And RetroArch's slot 0, "Game.state", which isn't one of the app's, goes to the last one: the others keep their numbers.
 */
std::string retroArchStateName(const std::string& name) {
    const auto state = withoutMetadata(name);
    const auto info = name.substr(state.size());
    const auto [rom, ending] = splitEnding(state);
    const auto [stem, extension] = splitEnding(rom);
    if (!stem.empty() && !extension.empty() && std::all_of(extension.begin(), extension.end(), [](char c) { return isWord(c) && c != '_'; })) {
        if (isSlot(ending)) return stem + ".state" + ending.back() + info;
        if (ending == "state" && catalog::findByUniqueExtension(extension) != nullptr) return stem + ".state.auto" + info;
    }
    return ending == "state" ? slotName(rom + ".rom", MAX_STATES - 1) + info : name;
}

/** Only letters and digits, without what's in brackets and words that come and go. */
std::string simplified(const std::string& name) {
    const auto lower = files::lowercase(name);
    std::string open, result, word;
    for (size_t i = 0; i < lower.size(); i++) {
        if (lower[i] == '(' || lower[i] == '[') {
            if (const auto end = lower.find_first_of(")]", i); end != std::string::npos) {
                open += ' ';
                i = end;
                continue;
            }
        }
        open += lower[i];
    }
    open += ' ';
    for (const char c : open) {
        if (isWord(c)) {
            word += c;
            continue;
        }
        if (word != "version" && word != "edition" && word != "the") result += word;
        word.clear();
    }
    std::erase(result, '_');
    return result;
}

} // namespace

std::optional<ImportKind> importKind(const std::string& fileName) {
    const auto [name, ending] = splitEnding(fileName);
    if (ending == "srm" || ending == "sav") return ImportKind::Battery;
    const auto [before, last] = splitEnding(withoutMetadata(fileName));
    if (isState(last) || isSlot(last) || (last == "auto" && splitEnding(before).second == "state")) return ImportKind::State;
    return std::nullopt;
}

bool isSavesFolder(const std::string& name) {
    const auto lower = files::lowercase(name);
    return lower == "saves" || lower == "states" || lower == "save";
}

std::string importStem(const std::string& fileName) {
    auto stem = fileName;
    while (true) {
        auto [before, ending] = splitEnding(stem);
        static constexpr std::array ENDINGS = {"srm", "sav", "png", "auto", "metadata"};
        if (ending.empty() || (std::ranges::count(ENDINGS, ending) == 0 && !isSlot(ending) && !isState(ending))) return stem;
        stem = before;
    }
}

std::optional<std::string> importSystem(const std::string& folderName, const std::string& fileName) {
    auto folder = files::lowercase(folderName);
    for (const auto* system : catalog::visibleSystems()) if (system->folder == folder) return folder;
    if (const auto core = coreFolders().find(folder); core != coreFolders().end()) return core->second;
    const auto extension = splitEnding(importStem(fileName)).second;
    if (extension.empty()) return std::nullopt;
    const auto* system = catalog::findByUniqueExtension(extension);
    return system != nullptr ? std::optional(system->folder) : std::nullopt;
}

std::string importedName(const std::string& fileName, const std::string& romFileName) {
    const auto name = importKind(fileName) == ImportKind::State ? retroArchStateName(fileName) : splitEnding(fileName).first + ".srm";
    return romFileName.empty() ? name : romStem(romFileName) + name.substr(importStem(name).size());
}

SaveMatcher::SaveMatcher(const std::vector<Game>& list) {
    for (const auto& game : list) {
        const auto stem = romStem(game.romFileName);
        games.push_back({game, files::lowercase(stem), simplified(stem), simplified(game.title)});
    }
}

const SaveMatcher::Game* SaveMatcher::find(const std::string& stem, const std::optional<std::string>& system) const {
    // A game of the same name for another console would lose its own save.
    const auto first = [&](const auto& matches) -> const Game* {
        for (const auto& known : games) if ((!system || known.game.system == *system) && matches(known)) return &known.game;
        return nullptr;
    };
    const auto exact = files::lowercase(stem);
    if (const auto* game = first([&](const Known& known) { return known.stem == exact; })) return game;
    const auto name = simplified(stem);
    if (name.size() < SHORTEST_MATCH) return nullptr;
    if (const auto* game = first([&](const Known& known) { return known.file == name || known.title == name; })) return game;

    const Game* only = nullptr;
    for (const auto& known : games) {
        if (system && known.game.system != *system) continue;
        const auto contains = [&](const std::string& other) {
            return other.size() >= SHORTEST_MATCH && (other.find(name) != std::string::npos || name.find(other) != std::string::npos);
        };
        if (!contains(known.file) && !contains(known.title)) continue;
        if (only != nullptr) return nullptr;
        only = &known.game;
    }
    return only;
}

} // namespace lemuroid::saves
