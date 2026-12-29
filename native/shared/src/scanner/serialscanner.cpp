// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit, based on Lemuroid by Filippo Scognamiglio (SerialScanner.kt).

#include "serialscanner.h"
#include "../util/ascii.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <string_view>
#include <vector>

namespace lemuroid::scanner {

namespace {

struct MagicNumber {
    size_t offset;
    const char* bytes;
    const char* systemId;
};

const MagicNumber MAGIC_NUMBERS[] = {
    { 0x0010, "SEGADISCSYSTEM", "scd" },
    { 0x8008, "PLAYSTATION", "psx" },
    { 0x9320, "PLAYSTATION", "psx" },
    { 0x8008, "PSP GAME", "psp" },
};

const std::vector<std::string> PSX_BASE_SERIALS = {
    "CPCS", "SCES", "SIPS", "SLKA", "SLPS", "SLUS", "ESPM", "SLED", "SCPS", "SCAJ", "PAPX",
    "SLES", "HPS", "LSP", "SLPM", "SCUS", "SCED",
};

const std::vector<std::string> PSP_BASE_SERIALS = {
    "ULES", "ULUS", "ULJS", "ULEM", "ULUM", "ULJM", "ULKS", "ULAS", "UCES", "UCUS", "UCJS",
    "UCAS", "NPEH", "NPUH", "NPJH", "NPEG", "NPEX", "NPUG", "NPJG", "NPJJ", "NPHG", "NPEZ",
    "NPUZ", "NPJZ", "NPUF", "NPUZ", "NPUG", "NPUX",
};

constexpr size_t KB = 1024;
constexpr size_t HEADER_SIZE = 64 * KB;
constexpr size_t PBP_HEADER_SIZE = 2 * 1024 * KB;
constexpr size_t PS_SERIAL_MAX_SIZE = 12;
constexpr size_t SEARCH_WINDOW = 8 * KB;
constexpr size_t SEARCH_SKIP = SEARCH_WINDOW - PS_SERIAL_MAX_SIZE;

constexpr size_t N3DS_SERIAL_OFFSET = 0x1150;
constexpr size_t N3DS_SERIAL_SIZE = 10;
constexpr size_t SEGACD_SERIAL_OFFSET = 0x193;
constexpr size_t SEGACD_SERIAL_SIZE = 16;
constexpr size_t SEGACD_REGION_OFFSET = 0x200;

std::string extensionOf(const std::string& fileName) {
    size_t dot = fileName.find_last_of('.');
    if (dot == std::string::npos) return "";
    return ascii::lowercase(fileName.substr(dot + 1));
}

/** [size] bytes from [offset] as text, like Kotlin's US-ASCII decoding (other bytes become U+FFFD). */
std::string asciiAt(const uint8_t* data, size_t dataSize, size_t offset, size_t size) {
    std::string result;
    if (offset >= dataSize) return result;
    size_t end = std::min(dataSize, offset + size);
    for (size_t i = offset; i < end; i++) {
        if (data[i] < 0x80) {
            result.push_back(static_cast<char>(data[i]));
        } else {
            result.append("\xEF\xBF\xBD");
        }
    }
    return result;
}

bool startsWithAny(const std::string& text, const std::vector<std::string>& prefixes) {
    return std::any_of(prefixes.begin(), prefixes.end(), [&](const std::string& prefix) {
        return text.compare(0, prefix.size(), prefix) == 0;
    });
}

/** Number of search windows needed to cover [streamSize] bytes (Kotlin's textSearch). */
size_t windowCount(size_t streamSize) {
    return (streamSize + SEARCH_SKIP - 1) / SEARCH_SKIP;
}

size_t searchBytesNeeded(size_t streamSize) {
    return (windowCount(streamSize) - 1) * SEARCH_SKIP + SEARCH_WINDOW;
}

/**
 * Looks for each of [queries] in overlapping windows over the first [streamSize] bytes and returns,
 * in order (window by window, then query by query), the [PS_SERIAL_MAX_SIZE] characters found at
 * each match.
 */
std::vector<std::string> textSearch(
    const std::vector<std::string>& queries,
    const uint8_t* data,
    size_t size,
    size_t streamSize
) {
    std::vector<std::string> results;
    size_t windows = windowCount(streamSize);
    for (size_t window = 0; window < windows; window++) {
        size_t start = window * SEARCH_SKIP;
        if (start >= size) break;
        size_t length = std::min(SEARCH_WINDOW, size - start);
        const uint8_t* windowData = data + start;
        for (const auto& query : queries) {
            const auto* found = std::search(
                windowData, windowData + length,
                reinterpret_cast<const uint8_t*>(query.data()),
                reinterpret_cast<const uint8_t*>(query.data()) + query.size()
            );
            if (found == windowData + length) continue;
            auto index = static_cast<size_t>(found - windowData);
            if (index + PS_SERIAL_MAX_SIZE > length) continue;
            results.push_back(asciiAt(windowData, length, index, PS_SERIAL_MAX_SIZE));
        }
    }
    return results;
}

bool isUpper(char c) { return c >= 'A' && c <= 'Z'; }

/** The end of the run of characters from [at] that pass [test]. */
template <typename Test>
size_t runEnd(const std::string& text, size_t at, Test test) {
    while (at < text.size() && test(text[at])) at++;
    return at;
}

}

std::optional<std::string> parsePSXSerial(const std::string& serial) {
    // ^([A-Z]+)-?([0-9]+)
    size_t lettersEnd = runEnd(serial, 0, isUpper);
    if (lettersEnd == 0) return std::nullopt;
    std::string letters = serial.substr(0, lettersEnd);
    size_t at = lettersEnd < serial.size() && serial[lettersEnd] == '-' ? lettersEnd + 1 : lettersEnd;
    size_t digitsEnd = runEnd(serial, at, ascii::isDigit);
    if (digitsEnd > at) return letters + "-" + serial.substr(at, digitsEnd - at);
    // ^([A-Z]+)_?([0-9]{3})\.([0-9]{2})
    at = lettersEnd < serial.size() && serial[lettersEnd] == '_' ? lettersEnd + 1 : lettersEnd;
    if (at + 6 > serial.size()) return std::nullopt;
    for (size_t i : {0, 1, 2, 4, 5}) {
        if (!ascii::isDigit(serial[at + i])) return std::nullopt;
    }
    if (serial[at + 3] != '.') return std::nullopt;
    return letters + "-" + serial.substr(at, 3) + serial.substr(at + 4, 2);
}

/** The first match of ([A-Z]+)?-?([0-9]+) ?-?([0-9]*) in [text]: prefix, number, postfix. */
std::optional<std::array<std::string, 3>> segaCdSerialParts(const std::string& text) {
    for (size_t start = 0; start < text.size(); start++) {
        size_t lettersEnd = runEnd(text, start, isUpper);
        size_t at = lettersEnd < text.size() && text[lettersEnd] == '-' ? lettersEnd + 1 : lettersEnd;
        size_t numberEnd = runEnd(text, at, ascii::isDigit);
        if (numberEnd == at) continue;
        size_t next = numberEnd;
        if (next < text.size() && text[next] == ' ') next++;
        if (next < text.size() && text[next] == '-') next++;
        size_t postfixEnd = runEnd(text, next, ascii::isDigit);
        return std::array<std::string, 3> {
            text.substr(start, lettersEnd - start),
            text.substr(at, numberEnd - at),
            text.substr(next, postfixEnd - next),
        };
    }
    return std::nullopt;
}

namespace {

DiskInfo extractInfoFor3DS(const uint8_t* data, size_t size) {
    return { asciiAt(data, size, N3DS_SERIAL_OFFSET, N3DS_SERIAL_SIZE), "3ds" };
}

DiskInfo extractInfoForSegaCD(const uint8_t* data, size_t size) {
    std::string rawSerial = asciiAt(data, size, SEGACD_SERIAL_OFFSET, SEGACD_SERIAL_SIZE);
    std::string regionId = asciiAt(data, size, SEGACD_REGION_OFFSET, 1);

    // The following rules come from here: https://github.com/libretro/RetroArch/pull/11719/files
    // and some guess work. They are by no means complete.
    std::vector<std::string> parts;
    if (auto match = segaCdSerialParts(rawSerial)) {
        auto [prefix, number, postfix] = *match;
        if (regionId == "E") postfix = "50";
        if (postfix == "00") postfix = "";
        for (const auto& part : { prefix, number, postfix }) {
            if (!part.empty()) parts.push_back(part);
        }
    }

    std::string serial;
    for (size_t i = 0; i < parts.size(); i++) {
        if (i > 0) serial += "-";
        serial += parts[i];
    }
    return { serial, "scd" };
}

DiskInfo extractPlayStationInfo(
    const std::vector<std::string>& queries,
    const char* systemId,
    const uint8_t* data,
    size_t size
) {
    if (size < HEADER_SIZE) return {};
    for (const auto& found : textSearch(queries, data, size, HEADER_SIZE)) {
        if (auto serial = parsePSXSerial(found)) return { serial, systemId };
    }
    return { std::nullopt, systemId };
}

DiskInfo extractInfoForPBP(const uint8_t* data, size_t size) {
    if (size < PBP_HEADER_SIZE) return {};

    std::vector<std::string> queries = PSP_BASE_SERIALS;
    queries.insert(queries.end(), PSX_BASE_SERIALS.begin(), PSX_BASE_SERIALS.end());

    for (const auto& found : textSearch(queries, data, size, PBP_HEADER_SIZE)) {
        auto serial = parsePSXSerial(found);
        if (!serial) continue;
        if (startsWithAny(*serial, PSX_BASE_SERIALS)) return { serial, "psx" };
        if (startsWithAny(*serial, PSP_BASE_SERIALS)) return { serial, "psp" };
        return { serial, std::nullopt };
    }
    return {};
}

DiskInfo standardExtractInfo(const uint8_t* data, size_t size) {
    size_t headerSize = std::min(size, HEADER_SIZE);
    const char* detectedSystem = nullptr;
    for (const auto& magic : MAGIC_NUMBERS) {
        size_t length = std::strlen(magic.bytes);
        // Small .bin files (Atari ROMs, BIOS files) are shorter than these offsets.
        if (headerSize >= magic.offset + length && std::memcmp(data + magic.offset, magic.bytes, length) == 0) {
            detectedSystem = magic.systemId;
            break;
        }
    }

    if (detectedSystem == nullptr) return {};
    std::string system = detectedSystem;
    if (system == "scd") return extractInfoForSegaCD(data, size);
    if (system == "psx") return extractPlayStationInfo(PSX_BASE_SERIALS, "psx", data, size);
    return extractPlayStationInfo(PSP_BASE_SERIALS, "psp", data, size);
}

} // namespace

size_t bytesNeeded(const std::string& fileName) {
    std::string extension = extensionOf(fileName);
    if (extension == "pbp") return searchBytesNeeded(PBP_HEADER_SIZE);
    if (extension == "iso" || extension == "bin") return searchBytesNeeded(HEADER_SIZE);
    if (extension == "3ds" || extension == "cci") return N3DS_SERIAL_OFFSET + N3DS_SERIAL_SIZE;
    return 0;
}

DiskInfo extractInfo(const std::string& fileName, const uint8_t* data, size_t size) {
    std::string extension = extensionOf(fileName);
    if (extension == "pbp") return extractInfoForPBP(data, size);
    if (extension == "iso" || extension == "bin") return standardExtractInfo(data, size);
    if (extension == "3ds" || extension == "cci") return extractInfoFor3DS(data, size);
    return {};
}

bool isDreamcastTrack(const uint8_t* data, size_t size) {
    constexpr std::string_view HEADER = "SEGA SEGAKATANA";
    // Whole sectors of a CD have 16 bytes before their data.
    for (const size_t offset : {size_t(0), size_t(16)}) {
        if (size >= offset + HEADER.size() && std::memcmp(data + offset, HEADER.data(), HEADER.size()) == 0) return true;
    }
    return false;
}

bool isGameEntry(int64_t compressedSize, int64_t archiveSize) {
    if (archiveSize <= 0 || compressedSize <= 0) return false;
    return static_cast<float>(compressedSize) / static_cast<float>(archiveSize) > 0.9f;
}

int maxCheckedZipEntries() {
    return 4;
}

bool needsCrc(int64_t size, bool hasSerial) {
    return size < 1'000'000'000LL && !hasSerial;
}

} // namespace lemuroid::scanner
