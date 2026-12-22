// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

/**
 * libretro names its covers after one release of each game, so many games have none under their own name: another
 * region, revision or set of languages, a translation, a prototype, ":" instead of " - "... This finds the
 * closest one that exists.
 */
namespace lemuroid::covers {

struct Cover {
    /** libretro's name of the console: the folder on its server. */
    std::string system;
    /** The picture's name, without ".png". */
    std::string name;
    /** The server's folder for it: box art, or the title screen or a picture of the game when it has none. */
    std::string folder = "Named_Boxarts";

    bool operator==(const Cover&) const = default;
};

/** What makes two names the same game: no tags, articles, accents or punctuation, and numbers as digits. */
std::string titleKey(std::string_view name);

/** The covers libretro has (covers.txt, made by scripts/covers/build.py). Safe to use from several threads. */
class CoverList {
public:
    explicit CoverList(std::string text);

    /** The cover for a game of the system (database name), by its names in order of preference. */
    std::optional<Cover> find(const std::string& system, const std::vector<std::string>& names);

private:
    /** Pieces of the text. */
    struct Entry {
        std::string_view name, realName, folder;
    };
    struct System {
        /** By title. */
        std::unordered_multimap<std::string, Entry> titles, parts;
    };

    const System& system(const std::string& name);

    const std::string text;
    std::map<std::string, std::string_view> sections;
    std::map<std::string, System> systems;
    std::mutex mutex;
};

} // namespace lemuroid::covers
