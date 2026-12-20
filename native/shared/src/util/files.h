// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: file helpers shared by the app logic.

#ifndef LEMUROID_SHARED_FILES_H
#define LEMUROID_SHARED_FILES_H

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace lemuroid::files {

/** A filesystem path from UTF-8 text (also right on Windows). */
std::filesystem::path pathOf(const std::string& utf8);

/** "a/b" joined with "c" as "a/b/c". */
std::string join(const std::string& directory, const std::string& name);

bool exists(const std::string& path);

/** The file's last modification, in milliseconds since 1970 (0 when it doesn't exist, like Java). */
int64_t modifiedTimeMs(const std::string& path);

/** Sets the file's last modification time. False when it couldn't. */
bool setModifiedTimeMs(const std::string& path, int64_t timeMs);

/** Deletes the file if it's there. */
bool remove(const std::string& path);

/** The file's CRC32 (zip's), or nothing when it can't be read. */
std::optional<uint32_t> crc32Of(const std::string& path);

/** CRC32 (zip's) of [size] bytes, continuing from [crc] (0 to start). */
uint32_t crc32(uint32_t crc, const uint8_t* data, size_t size);

/** "0d973c9d": a CRC as 8 lowercase hex digits. */
std::string crcToHex(uint32_t crc);

std::string lowercase(std::string text);

} // namespace lemuroid::files

#endif //LEMUROID_SHARED_FILES_H
