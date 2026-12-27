// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#ifndef LEMUROID_SHARED_PATCHES_H
#define LEMUROID_SHARED_PATCHES_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

/**
 * Patches of ROM hacks and translations (BPS, UPS and IPS). One with the game's name, next to the game, is used each
 * time it starts, as in RetroArch. The game's file never changes: the core gets a patched copy.
 */
namespace lemuroid::patches {

enum class Result {
    Applied,
    /** The game's file is already the patched one. */
    AlreadyApplied,
    /** Made for another version of the game. */
    WrongGame,
    /** Damaged, or not a patch. */
    Damaged,
};

/** Bigger games aren't patched: game and patched copy have to fit in memory. */
constexpr size_t MAX_SIZE = 512u * 1024 * 1024;

/** False for zips, discs of several files and compressed images: patches are made for the plain file. */
bool canPatch(const std::string& gameFileName);

/** The names a patch of the game can have, the best one first: "Game.sfc" gives "Game.bps", "Game.ups"... */
std::vector<std::string> patchNames(const std::string& gameFileName);

/** Changes [game] into the patched one. Any result but Applied leaves it as it was. */
Result applyPatch(std::vector<uint8_t>& game, const std::vector<uint8_t>& patch);

} // namespace lemuroid::patches

#endif //LEMUROID_SHARED_PATCHES_H
