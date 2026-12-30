// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.

#include "arcade.h"

#include <algorithm>
#include <fstream>
#include <map>
#include <sstream>
#include <unordered_map>

#include "util/files.h"
#include "util/zip.h"

namespace lemuroid::arcade {

namespace {

struct Place {
    const BiosSet* bios;
    std::string parent;
};

using Places = std::unordered_map<std::string, Place>;

void add(Places& places, const std::vector<std::string_view>& lines, const BiosSet* bios) {
    for (const auto line : lines) {
        std::istringstream games {std::string(line)};
        for (std::string game; games >> game;) {
            const auto colon = game.find(':');
            places[game.substr(0, colon)] = {bios, colon == std::string::npos ? "" : game.substr(colon + 1)};
        }
    }
}

Places placesOf(const Sets& sets) {
    Places result;
    for (const auto& bios : sets.bioses) add(result, bios.games, &bios);
    add(result, sets.games, nullptr);
    return result;
}

/** Null for a system that isn't an arcade one. */
const Places* placesFor(const std::string& system) {
    static const std::map<std::string, Places> all = {{"fbneo", placesOf(FBNEO)}, {"mame2003plus", placesOf(MAME2003PLUS)}};
    const auto found = all.find(system);
    return found == all.end() ? nullptr : &found->second;
}

} // namespace

std::optional<Romset> find(const std::string& systemDbName, const std::string& fileName) {
    const auto* places = placesFor(systemDbName);
    if (places == nullptr) return std::nullopt;
    const auto place = places->find(files::lowercase(fileName.substr(0, fileName.find_last_of('.'))));
    if (place == places->end()) return std::nullopt;
    Romset romset {place->second.parent, place->second.bios, {place->first + ".zip"}};
    // A version of a version is as deep as it gets; the limit is only for a table that's wrong.
    auto above = romset.parent;
    for (int depth = 0; depth < 5 && !above.empty(); depth++) {
        romset.zips.push_back(above + ".zip");
        const auto next = places->find(above);
        above = next == places->end() ? "" : next->second.parent;
    }
    if (romset.bios != nullptr) romset.zips.push_back(romset.bios->name + ".zip");
    return romset;
}

bool has(std::istream& zip, const BiosSet& bios) {
    const auto entries = zip::list(zip);
    return entries && std::ranges::any_of(*entries, [&](const zip::Entry& entry) {
        return std::ranges::find(bios.checksums, entry.crc) != bios.checksums.end();
    });
}

bool has(const std::string& zip, const BiosSet& bios) {
    std::ifstream file(files::pathOf(zip), std::ios::binary);
    return file && has(file, bios);
}

bool inSystemFolder(const std::string& systemDbName, const std::string& systemDirectory, const BiosSet& bios) {
    if (systemDbName != "fbneo") return false;
    const auto file = bios.name + ".zip";
    return has(files::join(files::join(systemDirectory, "fbneo"), file), bios) || has(files::join(systemDirectory, file), bios);
}

} // namespace lemuroid::arcade
