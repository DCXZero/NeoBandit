// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#ifndef LEMUROID_SHARED_ZIP_H
#define LEMUROID_SHARED_ZIP_H

#include <cstddef>
#include <cstdint>
#include <istream>
#include <optional>
#include <string>
#include <vector>

/** Reads zip files (stored and deflated entries, zip64 included; no encryption). Paths are UTF-8. */
namespace lemuroid::zip {

struct Entry {
    std::string name;
    uint64_t compressedSize = 0;
    uint64_t size = 0;
    uint32_t crc = 0;
    /** Internal: where the entry is and how it's compressed. */
    uint64_t headerOffset = 0;
    uint16_t method = 0;
    uint16_t flags = 0;

    bool isFolder() const { return !name.empty() && name.back() == '/'; }
};

/** The entries, in the zip's order; nothing if [path] isn't a zip that can be read. */
std::optional<std::vector<Entry>> list(const std::string& path);
std::optional<std::vector<Entry>> list(std::istream& file);

/** Writes [entry]'s contents to the file [target]. False (and no file) if it's damaged or can't be written. */
bool extract(const std::string& path, const Entry& entry, const std::string& target);

/** The first [size] bytes of [entry], or fewer if it's shorter or damaged. */
std::vector<uint8_t> start(const std::string& path, const Entry& entry, size_t size);

} // namespace lemuroid::zip

#endif //LEMUROID_SHARED_ZIP_H
