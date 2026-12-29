// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit, based on Lemuroid by Filippo Scognamiglio (SerialScanner.kt).

#ifndef LEMUROID_SHARED_SERIALSCANNER_H
#define LEMUROID_SHARED_SERIALSCANNER_H

#include <cstddef>
#include <cstdint>
#include <array>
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

/**
 * True for the start of the track that a Dreamcast disc starts from, the third one of most. extractInfo()
 * doesn't tell: the track alone isn't a game that can be opened, only the disc's .cue or .gdi is.
 */
bool isDreamcastTrack(const uint8_t* data, size_t size);

/** Reads the serial and system from the start of a game file ([size] bytes of it). */
DiskInfo extractInfo(const std::string& fileName, const uint8_t* data, size_t size);

/**
 * True if a zip entry is the game in a zip of [archiveSize] bytes: only single-game archives are
 * supported, so the game is an entry taking most of the archive (a fast check that avoids reading
 * the whole zip). Callers check the first few entries (maxCheckedZipEntries()).
 */
bool isGameEntry(int64_t compressedSize, int64_t archiveSize);

/** How many zip entries are checked with isGameEntry() before the zip is taken as a plain file. */
int maxCheckedZipEntries();

/** True if a file's CRC should be computed: no serial found, and small enough to read quickly. */
bool needsCrc(int64_t size, bool hasSerial);

/** A PlayStation serial as the database writes it ("SLUS_012.34" -> "SLUS-01234"), if it is one. */
std::optional<std::string> parsePSXSerial(const std::string& serial);

/** The first ([A-Z]+)?-?([0-9]+) ?-?([0-9]*) in a Sega CD header's serial: prefix, number, postfix. */
std::optional<std::array<std::string, 3>> segaCdSerialParts(const std::string& text);

} // namespace lemuroid::scanner

#endif //LEMUROID_SHARED_SERIALSCANNER_H
