// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S, based on Lemuroid by Filippo Scognamiglio (SerialScanner.kt).

#ifndef LEMUROID_SHARED_SERIALSCANNER_H
#define LEMUROID_SHARED_SERIALSCANNER_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace lemuroid::scanner {

/** What a disc or cartridge header says about the game. */
struct DiskInfo {
    // The game's serial (e.g. "SLUS-00594"), used to identify it in the game database.
    std::optional<std::string> serial;
    // The system's id as in the game database (e.g. "psx", "scd", "psp", "3ds").
    std::optional<std::string> systemId;
};

/**
 * How many bytes from the start of [fileName] extractInfo() needs (0: nothing to read, the format
 * has no serial). Fewer are fine when the file is shorter.
 */
size_t bytesNeeded(const std::string& fileName);

/** Reads the serial and system from the start of a game file ([size] bytes of it). */
DiskInfo extractInfo(const std::string& fileName, const uint8_t* data, size_t size);

} // namespace lemuroid::scanner

#endif //LEMUROID_SHARED_SERIALSCANNER_H
