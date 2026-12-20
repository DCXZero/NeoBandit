// SPDX-License-Identifier: GPL-3.0-or-later

#include "files.h"
#include "ascii.h"

#include <algorithm>
#include <chrono>
#include <utility>
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>

#ifndef _WIN32
#include <sys/stat.h>
#include <fcntl.h>
#endif

namespace lemuroid::files {

std::filesystem::path pathOf(const std::string& utf8) {
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
}

std::string join(const std::string& directory, const std::string& name) {
    if (directory.empty()) return name;
    if (directory.back() == '/') return directory + name;
    return directory + "/" + name;
}

bool exists(const std::string& path) {
    std::error_code error;
    return std::filesystem::exists(pathOf(path), error);
}

#ifndef _WIN32
int64_t modifiedTimeMs(const std::string& path) {
    struct stat info {};
    if (stat(path.c_str(), &info) != 0) return 0;
#ifdef __APPLE__
    return static_cast<int64_t>(info.st_mtimespec.tv_sec) * 1000 + info.st_mtimespec.tv_nsec / 1000000;
#else
    return static_cast<int64_t>(info.st_mtim.tv_sec) * 1000 + info.st_mtim.tv_nsec / 1000000;
#endif
}

bool setModifiedTimeMs(const std::string& path, int64_t timeMs) {
    struct timespec times[2];
    times[0].tv_sec = 0;
    times[0].tv_nsec = UTIME_OMIT;
    times[1].tv_sec = static_cast<time_t>(timeMs / 1000);
    times[1].tv_nsec = static_cast<long>((timeMs % 1000) * 1000000);
    return utimensat(AT_FDCWD, path.c_str(), times, 0) == 0;
}
#else
// Windows: through std::filesystem. Its file clock differs between standard libraries (MSVC's counts
// from 1601 in 100 ns steps; MinGW's libstdc++ converts with to_sys/from_sys).
namespace {

#ifdef _MSC_VER
constexpr int64_t WINDOWS_TO_UNIX_MS = 11644473600000LL;

int64_t toUnixMs(std::filesystem::file_time_type time) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(time.time_since_epoch()).count() - WINDOWS_TO_UNIX_MS;
}

std::filesystem::file_time_type fromUnixMs(int64_t timeMs) {
    return std::filesystem::file_time_type {
        std::chrono::duration_cast<std::filesystem::file_time_type::duration>(
            std::chrono::milliseconds(timeMs + WINDOWS_TO_UNIX_MS))
    };
}
#else
int64_t toUnixMs(std::filesystem::file_time_type time) {
    auto system = std::filesystem::file_time_type::clock::to_sys(time);
    return std::chrono::duration_cast<std::chrono::milliseconds>(system.time_since_epoch()).count();
}

std::filesystem::file_time_type fromUnixMs(int64_t timeMs) {
    std::chrono::sys_time<std::chrono::milliseconds> system {std::chrono::milliseconds(timeMs)};
    return std::chrono::time_point_cast<std::filesystem::file_time_type::duration>(
        std::filesystem::file_time_type::clock::from_sys(system));
}
#endif

} // namespace

int64_t modifiedTimeMs(const std::string& path) {
    std::error_code error;
    auto time = std::filesystem::last_write_time(pathOf(path), error);
    if (error) return 0;
    return toUnixMs(time);
}

bool setModifiedTimeMs(const std::string& path, int64_t timeMs) {
    std::error_code error;
    std::filesystem::last_write_time(pathOf(path), fromUnixMs(timeMs), error);
    return !error;
}
#endif

bool remove(const std::string& path) {
    std::error_code error;
    return std::filesystem::remove(pathOf(path), error);
}

namespace {

const std::array<uint32_t, 256>& crcTable() {
    static const auto table = [] {
        std::array<uint32_t, 256> result {};
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            result[i] = c;
        }
        return result;
    }();
    return table;
}

}

uint32_t crc32(uint32_t crc, const uint8_t* data, size_t size) {
    const auto& table = crcTable();
    crc = ~crc;
    for (size_t i = 0; i < size; i++) crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

std::optional<uint32_t> crc32Of(const std::string& path) {
    std::ifstream input(pathOf(path), std::ios::binary);
    if (!input) return std::nullopt;
    std::vector<char> buffer(64 * 1024);
    uint32_t crc = 0;
    while (input) {
        input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        std::streamsize read = input.gcount();
        if (read > 0) crc = crc32(crc, reinterpret_cast<const uint8_t*>(buffer.data()), static_cast<size_t>(read));
    }
    if (input.bad()) return std::nullopt;
    return crc;
}

std::string crcToHex(uint32_t crc) {
    char buffer[9];
    std::snprintf(buffer, sizeof(buffer), "%08x", crc);
    return buffer;
}

std::string lowercase(std::string text) {
    return ascii::lowercase(std::move(text));
}

} // namespace lemuroid::files
