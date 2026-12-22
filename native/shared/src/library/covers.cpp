// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.

#include "covers.h"

#include <algorithm>
#include <array>
#include <set>
#include <tuple>

#include "../catalog/catalog.h"
#include "../util/ascii.h"

namespace lemuroid::covers {

namespace {

using Names = std::vector<std::string>;

/** Shorter names shared by two games ("Tom & Jerry") say too little to go by. */
constexpr size_t SHORTEST_PART = 6;

/** Systems whose covers do for a game that has none in its own: the same games or cartridges. */
const std::map<std::string, std::string> RELATED = {
    {"fbneo", "mame2003plus"}, {"mame2003plus", "fbneo"}, {"neogeocd", "fbneo"}, {"gb", "gbc"},
    {"gbc", "gb"},             {"ngp", "ngc"},            {"ngc", "ngp"},        {"ws", "wsc"},
    {"wsc", "ws"},
};

const std::set<std::string, std::less<>> SMALL_WORDS = {"the", "a", "an", "and", "version", "edition"};

/** Not "i", "v" and "x": they're often letters (Mega Man X). */
const std::map<std::string, std::string, std::less<>> NUMERALS = {
    {"ii", "2"}, {"iii", "3"}, {"iv", "4"},  {"vi", "6"},   {"vii", "7"},   {"viii", "8"},
    {"ix", "9"}, {"xi", "11"}, {"xii", "12"}, {"xiii", "13"}, {"xiv", "14"}, {"xv", "15"},
};

const std::map<std::string, std::string, std::less<>> SHORT_REGIONS = {
    {"u", "usa"}, {"us", "usa"}, {"e", "europe"}, {"eu", "europe"}, {"j", "japan"}, {"jp", "japan"},
    {"w", "world"}, {"ju", "japan"}, {"ue", "usa"}, {"jue", "world"},
};
const std::set<std::string, std::less<>> EUROPE = {
    "europe", "spain", "france", "germany", "italy", "uk", "united kingdom", "netherlands", "sweden", "denmark",
    "norway", "finland", "portugal", "poland", "russia", "greece", "austria", "belgium", "switzerland",
    "scandinavia", "australia", "new zealand",
};
const std::set<std::string, std::less<>> ASIA = {"japan", "asia", "korea", "taiwan", "china", "hong kong"};
const std::set<std::string, std::less<>> AMERICA = {"usa", "canada", "brazil", "mexico", "latin america", "world"};

/** Releases with a cover of their own, if any, that isn't the game's. */
const std::array<std::string_view, 15> SPECIAL = {
    "demo", "proto", "beta", "sample", "kiosk", "pirate", "hack", "bootleg", "virtual console", "aftermarket",
    "unl", "taikenban", "alternate", "promo", "trial",
};

/** The letter without its accent, for the ones in game names (UTF-8, two bytes); 0: something else. */
char withoutAccent(unsigned char first, unsigned char second) {
    if (first == 0xC3) {
        static constexpr char letters[] = "aaaaaaaceeeeiiiidnooooo\0ouuuuyts";
        return letters[(second - 0x80) & 0x1F];
    }
    if (first == 0xC4) return second == 0x80 || second == 0x81 ? 'a' : second == 0x92 || second == 0x93 ? 'e' : second == 0xAA || second == 0xAB ? 'i' : 0;
    if (first == 0xC5) return second == 0x8C || second == 0x8D || second == 0x92 || second == 0x93 ? 'o' : second == 0xAA || second == 0xAB ? 'u' : 0;
    return 0;
}

std::string_view trimmed(std::string_view text) {
    while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
    while (!text.empty() && text.back() == ' ') text.remove_suffix(1);
    return text;
}

/** "Name (USA) (Rev 1) [h]": the name, and the tags in lowercase. */
struct Parsed {
    std::string title;
    Names tags;
    /** The tags in [], dumps and hacks. */
    size_t square = 0;
};

Parsed parse(std::string_view name) {
    Parsed parsed;
    for (size_t i = 0; i < name.size(); i++) {
        const char close = name[i] == '(' ? ')' : name[i] == '[' ? ']' : 0;
        const auto end = close ? name.find(close, i) : std::string_view::npos;
        if (end == std::string_view::npos) {
            parsed.title += name[i];
            continue;
        }
        auto tag = ascii::lowercase(std::string(name.substr(i + 1, end - i - 1)));
        // As in the covers' names.
        for (char& c : tag) if (c == '/' || c == '&' || c == ':') c = '_';
        parsed.tags.push_back(std::move(tag));
        if (close == ']') parsed.square++;
        i = end;
    }
    return parsed;
}

std::string keyOf(std::string_view title) {
    Names words(1);
    for (size_t i = 0; i < title.size(); i++) {
        const auto c = static_cast<unsigned char>(title[i]);
        if (ascii::isAlnum(title[i])) {
            words.back() += ascii::lower(title[i]);
        } else if (c >= 0x80) {
            const char letter = i + 1 < title.size() ? withoutAccent(c, static_cast<unsigned char>(title[i + 1])) : 0;
            if (letter) i++;
            words.back() += letter ? letter : title[i];
        } else if (title[i] != '\'' && !words.back().empty()) {
            words.emplace_back();
        }
    }
    std::string key;
    for (const auto& word : words) {
        if (SMALL_WORDS.count(word)) continue;
        const auto numeral = NUMERALS.find(word);
        key += numeral == NUMERALS.end() ? word : numeral->second;
    }
    // Nothing else in the name ("The And").
    if (key.empty()) for (const auto& word : words) key += word;
    return key;
}

/** Each name of a game with several: "A / B", "A ~ B" and libretro's "A _ B". */
Names partKeys(std::string_view title) {
    Names parts;
    size_t start = 0;
    for (size_t i = 0; i + 2 < title.size(); i++) {
        if (title[i] != ' ' || title[i + 2] != ' ' || (title[i + 1] != '/' && title[i + 1] != '~' && title[i + 1] != '_')) continue;
        parts.push_back(keyOf(title.substr(start, i - start)));
        start = i + 3;
    }
    if (start == 0) return {};
    parts.push_back(keyOf(title.substr(start)));
    parts.erase(std::remove_if(parts.begin(), parts.end(), [](const auto& part) { return part.size() < SHORTEST_PART; }), parts.end());
    return parts;
}

std::set<std::string> regionsOf(const Names& tags) {
    std::set<std::string> regions;
    for (const auto& tag : tags) {
        for (size_t start = 0; start <= tag.size();) {
            const auto end = std::min(tag.find(',', start), tag.size());
            std::string region(trimmed(std::string_view(tag).substr(start, end - start)));
            if (const auto full = SHORT_REGIONS.find(region); full != SHORT_REGIONS.end()) region = full->second;
            if (EUROPE.count(region) || ASIA.count(region) || AMERICA.count(region)) regions.insert(region);
            start = end + 1;
        }
    }
    return regions;
}

/** How far the cover's region is from the game's: 0 is the same. */
int regionDistance(const std::set<std::string>& game, const std::set<std::string>& cover) {
    for (const auto& region : game) if (cover.count(region)) return 0;
    const auto anyIn = [](const auto& regions, const auto& group) {
        return std::any_of(regions.begin(), regions.end(), [&](const auto& region) { return group.count(region) > 0; });
    };
    int distance = 1;
    if (anyIn(game, EUROPE)) {
        if (cover.count("europe")) return distance;
        distance++;
    } else if (anyIn(game, ASIA)) {
        if (cover.count("japan")) return distance;
        distance++;
    }
    if (cover.count("world")) return distance;
    if (cover.count("usa")) return distance + 1;
    if (cover.count("europe")) return distance + 2;
    if (cover.count("japan")) return distance + 3;
    return distance + 4;
}

bool isSpecial(const std::string& tag) {
    return std::any_of(SPECIAL.begin(), SPECIAL.end(), [&](auto word) { return tag.find(word) != std::string::npos; });
}

/** Lower is closer. The name goes last so the answer is always the same. */
auto distance(const Parsed& game, std::string_view coverName) {
    const auto cover = parse(coverName);
    int special = 0, different = 0;
    for (const auto& tag : cover.tags) {
        if (std::find(game.tags.begin(), game.tags.end(), tag) != game.tags.end()) continue;
        different++;
        special += isSpecial(tag);
    }
    for (const auto& tag : game.tags) different += std::find(cover.tags.begin(), cover.tags.end(), tag) == cover.tags.end();
    return std::tuple(special, cover.square > game.square, regionDistance(regionsOf(game.tags), regionsOf(cover.tags)), different, coverName.size(), coverName);
}

} // namespace

std::string titleKey(std::string_view name) { return keyOf(parse(name).title); }

CoverList::CoverList(std::string list) : text(std::move(list)) {
    const std::string_view all = text;
    for (size_t start = 0; start < all.size() && all[start] == '#';) {
        const auto line = std::min(all.find('\n', start), all.size());
        const auto next = all.find("\n#", line);
        const auto end = next == std::string_view::npos ? all.size() : next + 1;
        if (line < end) sections[std::string(all.substr(start + 1, line - start - 1))] = all.substr(line + 1, end - line - 1);
        start = end;
    }
}

const CoverList::System& CoverList::system(const std::string& name) {
    const std::lock_guard lock(mutex);
    const auto [found, isNew] = systems.try_emplace(name);
    auto& system = found->second;
    const auto section = sections.find(name);
    if (!isNew || section == sections.end()) return system;
    for (size_t start = 0; start < section->second.size();) {
        const auto end = std::min(section->second.find('\n', start), section->second.size());
        const auto line = section->second.substr(start, end - start);
        start = end + 1;
        std::array<std::string_view, 3> fields;
        for (size_t field = 0, from = 0; field < fields.size() && from <= line.size(); field++) {
            const auto to = std::min(line.find('\t', from), line.size());
            fields[field] = line.substr(from, to - from);
            from = to + 1;
        }
        const Entry cover{fields[0], fields[1].empty() ? fields[0] : fields[1],
                          fields[2] == "T" ? "Named_Titles" : fields[2] == "S" ? "Named_Snaps" : "Named_Boxarts"};
        const auto title = parse(cover.name).title;
        if (auto key = keyOf(title); !key.empty()) system.titles.emplace(std::move(key), cover);
        for (auto& part : partKeys(title)) system.parts.emplace(std::move(part), cover);
    }
    return system;
}

std::optional<Cover> CoverList::find(const std::string& systemName, const std::vector<std::string>& names) {
    std::vector<std::string> places = {systemName};
    if (const auto related = RELATED.find(systemName); related != RELATED.end()) places.push_back(related->second);
    std::optional<Cover> screen;
    for (const auto& place : places) {
        const auto& covers = system(place);
        for (const auto& name : names) {
            const auto game = parse(name);
            const auto closest = [&](const auto& titles, const std::string& key) -> std::optional<Cover> {
                const auto [first, last] = titles.equal_range(key);
                if (key.empty() || first == last) return std::nullopt;
                const auto order = [&](const Entry& cover) { return std::pair(cover.folder != "Named_Boxarts", distance(game, cover.name)); };
                const auto best = std::min_element(first, last, [&](const auto& a, const auto& b) { return order(a.second) < order(b.second); });
                // The MAME version used has no covers of its own.
                const auto* info = catalog::findSystemByDbName(place);
                Cover cover{place == "mame2003plus" ? "MAME" : info ? info->libretroFullName : place,
                            std::string(best->second.realName), std::string(best->second.folder)};
                if (cover.folder == "Named_Boxarts") return cover;
                if (!screen) screen = std::move(cover);
                return std::nullopt;
            };
            const auto key = keyOf(game.title);
            if (auto cover = closest(covers.titles, key)) return cover;
            if (auto cover = closest(covers.parts, key)) return cover;
            for (const auto& part : partKeys(game.title)) {
                if (auto cover = closest(covers.titles, part)) return cover;
            }
        }
    }
    return screen;
}

} // namespace lemuroid::covers
