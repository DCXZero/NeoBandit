// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "util/zip.h"

#include <zlib.h>

#include <algorithm>
#include <fstream>

#include "util/files.h"

namespace lemuroid::zip {

namespace {

constexpr uint32_t LOCAL_HEADER = 0x04034b50, CENTRAL_HEADER = 0x02014b50, END = 0x06054b50;
constexpr uint32_t END64 = 0x06064b50, END64_LOCATOR = 0x07064b50;
constexpr size_t LOCAL_SIZE = 30, CENTRAL_SIZE = 46, END_SIZE = 22, END64_SIZE = 56, LOCATOR_SIZE = 20;
/** A zip with a bigger file list than this isn't a game. */
constexpr uint64_t MAX_DIRECTORY = 64 * 1024 * 1024;

uint16_t u16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
uint32_t u32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
uint64_t u64(const uint8_t* p) { return u32(p) | uint64_t(u32(p + 4)) << 32; }

bool readAt(std::istream& file, uint64_t offset, uint8_t* data, size_t size) {
    file.clear();
    file.seekg(std::streamoff(offset));
    return bool(file.read(reinterpret_cast<char*>(data), std::streamsize(size)));
}

/** The 64-bit values an entry keeps apart when they don't fit in its header, in this fixed order. */
void readZip64(const uint8_t* extra, size_t length, Entry& entry) {
    for (size_t at = 0; at + 4 <= length;) {
        const size_t size = u16(extra + at + 2);
        if (at + 4 + size > length) return;
        if (u16(extra + at) == 1) {
            const uint8_t* value = extra + at + 4;
            size_t left = size;
            for (uint64_t* field : {&entry.size, &entry.compressedSize, &entry.headerOffset}) {
                if (*field != 0xFFFFFFFF || left < 8) continue;
                *field = u64(value);
                value += 8;
                left -= 8;
            }
            return;
        }
        at += 4 + size;
    }
}

} // namespace

std::optional<std::vector<Entry>> list(const std::string& path) {
    std::ifstream file(files::pathOf(path), std::ios::binary);
    return file ? list(file) : std::nullopt;
}

std::optional<std::vector<Entry>> list(std::istream& file) {
    file.seekg(0, std::ios::end);
    const auto end = int64_t(file.tellg());
    if (end < int64_t(END_SIZE)) return std::nullopt;
    const auto fileSize = uint64_t(end);

    // The end record is last, before a comment of up to 65535 bytes.
    const uint64_t tailSize = std::min<uint64_t>(fileSize, END_SIZE + 0xFFFF);
    const uint64_t tailStart = fileSize - tailSize;
    std::vector<uint8_t> tail(tailSize);
    if (!readAt(file, tailStart, tail.data(), tail.size())) return std::nullopt;
    size_t at = tail.size() - END_SIZE + 1;
    while (at > 0 && u32(&tail[at - 1]) != END) at--;
    if (at == 0) return std::nullopt;
    const uint8_t* record = &tail[at - 1];
    uint64_t count = u16(record + 10), directorySize = u32(record + 12), directory = u32(record + 16);

    if (count == 0xFFFF || directorySize == 0xFFFFFFFF || directory == 0xFFFFFFFF) {
        const uint64_t endOffset = tailStart + (at - 1);
        uint8_t locator[LOCATOR_SIZE], big[END64_SIZE];
        if (endOffset >= LOCATOR_SIZE && readAt(file, endOffset - LOCATOR_SIZE, locator, sizeof(locator)) &&
            u32(locator) == END64_LOCATOR && readAt(file, u64(locator + 8), big, sizeof(big)) && u32(big) == END64) {
            count = u64(big + 32);
            directorySize = u64(big + 40);
            directory = u64(big + 48);
        }
    }
    if (directory > fileSize || directorySize > fileSize - directory || directorySize > MAX_DIRECTORY) return std::nullopt;

    std::vector<uint8_t> data(directorySize);
    if (directorySize > 0 && !readAt(file, directory, data.data(), data.size())) return std::nullopt;
    std::vector<Entry> entries;
    for (size_t p = 0; count > 0; count--) {
        if (data.size() - p < CENTRAL_SIZE || u32(&data[p]) != CENTRAL_HEADER) return std::nullopt;
        const uint8_t* header = &data[p];
        const size_t nameLength = u16(header + 28), extraLength = u16(header + 30), commentLength = u16(header + 32);
        if (data.size() - p < CENTRAL_SIZE + nameLength + extraLength + commentLength) return std::nullopt;
        Entry entry;
        entry.flags = u16(header + 8);
        entry.method = u16(header + 10);
        entry.crc = u32(header + 16);
        entry.compressedSize = u32(header + 20);
        entry.size = u32(header + 24);
        entry.headerOffset = u32(header + 42);
        entry.name.assign(reinterpret_cast<const char*>(header + CENTRAL_SIZE), nameLength);
        readZip64(header + CENTRAL_SIZE + nameLength, extraLength, entry);
        entries.push_back(std::move(entry));
        p += CENTRAL_SIZE + nameLength + extraLength + commentLength;
    }
    return entries;
}

/** Gives [write] the entry's contents, piece by piece, until it returns false. */
template <typename Write>
static bool extractTo(std::ifstream& file, const Entry& entry, Write write) {
    constexpr uint16_t ENCRYPTED = 1, STORED = 0, DEFLATED = 8;
    if ((entry.flags & ENCRYPTED) != 0 || (entry.method != STORED && entry.method != DEFLATED)) return false;
    uint8_t header[LOCAL_SIZE];
    if (!readAt(file, entry.headerOffset, header, sizeof(header)) || u32(header) != LOCAL_HEADER) return false;
    file.seekg(std::streamoff(entry.headerOffset + LOCAL_SIZE + u16(header + 26) + u16(header + 28)));

    z_stream stream {};
    const bool deflated = entry.method == DEFLATED;
    if (deflated && inflateInit2(&stream, -MAX_WBITS) != Z_OK) return false;
    std::vector<uint8_t> input(1 << 16), out(1 << 18);
    uint64_t left = entry.compressedSize, written = 0;
    uint32_t crc = 0;
    bool ok = true, ended = !deflated && left == 0;
    // More than the entry says it holds is damage, or a trap: it stops there.
    auto put = [&](const uint8_t* data, size_t size) {
        written += size;
        if (written > entry.size) return false;
        crc = files::crc32(crc, data, size);
        return write(data, size);
    };
    while (ok && !ended) {
        const auto size = size_t(std::min<uint64_t>(left, input.size()));
        if (size == 0 || !file.read(reinterpret_cast<char*>(input.data()), std::streamsize(size))) {
            ok = false;
            break;
        }
        left -= size;
        if (!deflated) {
            ok = put(input.data(), size);
            ended = left == 0;
            continue;
        }
        stream.next_in = input.data();
        stream.avail_in = uInt(size);
        do {
            stream.next_out = out.data();
            stream.avail_out = uInt(out.size());
            const int result = inflate(&stream, Z_NO_FLUSH);
            ended = result == Z_STREAM_END;
            ok = (ended || result == Z_OK || result == Z_BUF_ERROR) && put(out.data(), out.size() - stream.avail_out);
        } while (ok && !ended && stream.avail_out == 0);
    }
    if (deflated) inflateEnd(&stream);
    return ok && written == entry.size && crc == entry.crc;
}

bool extract(const std::string& path, const Entry& entry, const std::string& target) {
    std::ifstream file(files::pathOf(path), std::ios::binary);
    if (!file) return false;
    bool ok = false;
    {
        std::ofstream output(files::pathOf(target), std::ios::binary | std::ios::trunc);
        if (!output) return false;
        ok = extractTo(file, entry, [&](const uint8_t* data, size_t size) {
            return bool(output.write(reinterpret_cast<const char*>(data), std::streamsize(size)));
        });
        output.close();
        // A full disk may only show when closing.
        ok = ok && !output.fail();
    }
    if (!ok) files::remove(target);
    return ok;
}

std::vector<uint8_t> start(const std::string& path, const Entry& entry, size_t size) {
    std::vector<uint8_t> result;
    std::ifstream file(files::pathOf(path), std::ios::binary);
    if (!file || size == 0) return result;
    extractTo(file, entry, [&](const uint8_t* data, size_t count) {
        result.insert(result.end(), data, data + std::min(count, size - result.size()));
        return result.size() < size;
    });
    return result;
}

} // namespace lemuroid::zip
