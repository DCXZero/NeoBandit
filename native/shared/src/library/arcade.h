// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.

#ifndef LEMUROID_SHARED_ARCADE_H
#define LEMUROID_SHARED_ARCADE_H

#include <cstdint>
#include <istream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/**
 * What the arcade cores' romsets are to each other. A game's files, and those of the BIOS it needs, may be in the game's own .zip (non-merged sets that have
 * them), in its parent's or in a .zip of their own (split and merged sets, and most non-merged ones).
 */
namespace lemuroid::arcade {

struct BiosSet {
    /** Its name, as in "neogeo.zip". */
    std::string name;
    /** Of its files. A core finds them by these, whatever their names are. */
    std::vector<uint32_t> checksums;
    /** The games that need it, with the set each is a version of: "mslug3 mslug3a:mslug3". */
    std::vector<std::string_view> games;
};

/** Of a core. */
struct Sets {
    std::vector<BiosSet> bioses;
    /** The games that need none and are a version of another. */
    std::vector<std::string_view> games;
};
extern const Sets FBNEO, MAME2003PLUS;

struct Romset {
    /** The set it's a version of, or empty. */
    std::string parent;
    /** Null: it needs none. */
    const BiosSet* bios;
    /** Where the core looks for its files: its own .zip, those it's a version of, and the BIOS set's. */
    std::vector<std::string> zips;
};

/** The one in [fileName] ("mslug3.zip") of a system (its database name); nothing if it's all by itself, or not of an arcade system. */
std::optional<Romset> find(const std::string& systemDbName, const std::string& fileName);

/** [zip], a path or the file itself, has files of the BIOS. */
bool has(const std::string& zip, const BiosSet& bios);
bool has(std::istream& zip, const BiosSet& bios);

/** The core has them in its part of the BIOS folder. Only FBNeo looks there. */
bool inSystemFolder(const std::string& systemDbName, const std::string& systemDirectory, const BiosSet& bios);

} // namespace lemuroid::arcade

#endif //LEMUROID_SHARED_ARCADE_H
