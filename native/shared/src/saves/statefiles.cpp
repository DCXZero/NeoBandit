// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: RetroArchStates.kt.

#include "statefiles.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <zlib.h>

namespace lemuroid::statefiles {

namespace {

constexpr size_t RZIP_HEADER_SIZE = 20;
constexpr size_t RASTATE_HEADER_SIZE = 8;
constexpr uint32_t RZIP_CHUNK_SIZE = 128 * 1024;
constexpr const char RZIP_MAGIC[] = "#RZIPv";
constexpr const char RASTATE_MAGIC[] = "RASTATE";
/** No state is this big: a size above it means a damaged file. */
constexpr uint64_t MAX_STATE_SIZE = 2ULL * 1024 * 1024 * 1024;

bool startsWith(const uint8_t* data, size_t size, const char* prefix) {
    size_t length = std::strlen(prefix);
    return size >= length && std::memcmp(data, prefix, length) == 0;
}

uint32_t readU32(const uint8_t* p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

uint64_t readU64(const uint8_t* p) {
    return uint64_t(readU32(p)) | uint64_t(readU32(p + 4)) << 32;
}

void writeU32(std::vector<uint8_t>& out, uint32_t value) {
    for (int i = 0; i < 4; i++) out.push_back(static_cast<uint8_t>(value >> (8 * i)));
}

void writeU64(std::vector<uint8_t>& out, uint64_t value) {
    for (int i = 0; i < 8; i++) out.push_back(static_cast<uint8_t>(value >> (8 * i)));
}

/** Inflates one zlib stream onto [out]. */
bool inflateChunk(const uint8_t* data, size_t size, std::vector<uint8_t>& out, uint64_t limit) {
    z_stream stream{};
    if (inflateInit(&stream) != Z_OK) return false;
    stream.next_in = const_cast<Bytef*>(data);
    stream.avail_in = static_cast<uInt>(size);
    uint8_t buffer[64 * 1024];
    int result;
    do {
        stream.next_out = buffer;
        stream.avail_out = sizeof(buffer);
        result = inflate(&stream, Z_NO_FLUSH);
        if (result != Z_OK && result != Z_STREAM_END) break;
        size_t produced = sizeof(buffer) - stream.avail_out;
        if (out.size() + produced > limit) {
            result = Z_DATA_ERROR;
            break;
        }
        out.insert(out.end(), buffer, buffer + produced);
        if (produced == 0 && stream.avail_in == 0) break;
    } while (result != Z_STREAM_END);
    inflateEnd(&stream);
    // As before: a chunk cut short still gives what it had; the total size check catches it.
    return result == Z_STREAM_END || result == Z_OK || result == Z_BUF_ERROR;
}

std::optional<std::vector<uint8_t>> decodeRzip(const uint8_t* data, size_t size) {
    if (size < RZIP_HEADER_SIZE) return std::nullopt;
    uint64_t totalSize = readU64(data + 12);
    if (totalSize > MAX_STATE_SIZE) return std::nullopt;
    std::vector<uint8_t> out;
    // Not more than the data could hold (a damaged header can claim gigabytes): it grows as it inflates.
    out.reserve(static_cast<size_t>(std::min<uint64_t>(totalSize, uint64_t(size) * 4)));
    size_t position = RZIP_HEADER_SIZE;
    while (size - position >= 4) {
        uint32_t compressedSize = readU32(data + position);
        position += 4;
        if (compressedSize > size - position) return std::nullopt;
        if (!inflateChunk(data + position, compressedSize, out, totalSize)) return std::nullopt;
        position += compressedSize;
    }
    if (out.size() != totalSize) return std::nullopt;
    return out;
}

std::optional<std::vector<uint8_t>> decodeGzip(const uint8_t* data, size_t size) {
    z_stream stream{};
    if (inflateInit2(&stream, 15 + 16) != Z_OK) return std::nullopt; // gzip header
    stream.next_in = const_cast<Bytef*>(data);
    stream.avail_in = static_cast<uInt>(size);
    std::vector<uint8_t> out;
    uint8_t buffer[64 * 1024];
    int result;
    do {
        stream.next_out = buffer;
        stream.avail_out = sizeof(buffer);
        result = inflate(&stream, Z_NO_FLUSH);
        if (result != Z_OK && result != Z_STREAM_END) break;
        out.insert(out.end(), buffer, buffer + (sizeof(buffer) - stream.avail_out));
        if (out.size() > MAX_STATE_SIZE) {
            result = Z_DATA_ERROR;
            break;
        }
        // Concatenated gzip members (as GZIPInputStream reads them).
        if (result == Z_STREAM_END && stream.avail_in > 0) {
            inflateReset(&stream);
            result = Z_OK;
        }
    } while (result != Z_STREAM_END);
    inflateEnd(&stream);
    if (result != Z_STREAM_END) return std::nullopt;
    return out;
}

/**
 * RASTATE: an 8-byte header ("RASTATE" + version), then blocks of [4-byte id, 4-byte little-endian
 * size, data] padded to 8 bytes (or not, in some versions).
 */
std::optional<std::vector<uint8_t>> findRastateBlock(const std::vector<uint8_t>& bytes, const char* blockId, bool aligned) {
    size_t position = RASTATE_HEADER_SIZE;
    while (bytes.size() >= position + 8) {
        std::string id(reinterpret_cast<const char*>(bytes.data() + position), 4);
        uint32_t blockSize = readU32(bytes.data() + position + 4);
        position += 8;
        if (blockSize > 0x7FFFFFFF || blockSize > bytes.size() - position) return std::nullopt;
        if (id == blockId) return std::vector<uint8_t>(bytes.begin() + position, bytes.begin() + position + blockSize);
        if (id == "END ") return std::nullopt;
        size_t skip = aligned ? (static_cast<size_t>(blockSize) + 7) / 8 * 8 : blockSize;
        if (skip > bytes.size() - position) return std::nullopt;
        position += skip;
    }
    return std::nullopt;
}

} // namespace

std::vector<uint8_t> encodeRzip(const uint8_t* state, size_t size) {
    if (size > MAX_STATE_SIZE) return {};
    std::vector<uint8_t> out;
    out.reserve(size / 2 + RZIP_HEADER_SIZE);
    out.insert(out.end(), RZIP_MAGIC, RZIP_MAGIC + 6);
    out.push_back(1);
    out.push_back('#');
    writeU32(out, RZIP_CHUNK_SIZE);
    writeU64(out, size);

    std::vector<uint8_t> chunk(compressBound(RZIP_CHUNK_SIZE));
    for (size_t offset = 0; offset < size; offset += RZIP_CHUNK_SIZE) {
        size_t length = std::min<size_t>(RZIP_CHUNK_SIZE, size - offset);
        uLongf compressedSize = chunk.size();
        if (compress2(chunk.data(), &compressedSize, state + offset, length, Z_DEFAULT_COMPRESSION) != Z_OK) {
            return {};
        }
        writeU32(out, static_cast<uint32_t>(compressedSize));
        out.insert(out.end(), chunk.begin(), chunk.begin() + static_cast<long>(compressedSize));
    }
    return out;
}

std::optional<std::vector<uint8_t>> decode(const uint8_t* data, size_t size) {
    // zlib takes 32-bit sizes; no state file is this big.
    if (size > 0xFFFFFFFFu) return std::nullopt;
    std::optional<std::vector<uint8_t>> unpacked;
    if (startsWith(data, size, RZIP_MAGIC)) {
        unpacked = decodeRzip(data, size);
        if (!unpacked) return std::nullopt;
    } else if (size > 2 && data[0] == 0x1f && data[1] == 0x8b) {
        unpacked = decodeGzip(data, size);
        if (!unpacked) return std::nullopt;
    } else {
        unpacked = std::vector<uint8_t>(data, data + size);
    }
    if (!startsWith(unpacked->data(), unpacked->size(), RASTATE_MAGIC)) return unpacked;
    for (bool aligned : {true, false}) {
        if (auto memory = findRastateBlock(*unpacked, "MEM ", aligned)) return memory;
    }
    return std::nullopt;
}

bool isSoundState(const uint8_t* data, size_t size) {
    if (size == 0) return false;
    auto state = decode(data, size);
    return state && !state->empty();
}

} // namespace lemuroid::statefiles
