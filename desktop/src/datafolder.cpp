// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "datafolder.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <stdexcept>

#include "util/files.h"

namespace fs = std::filesystem;
using lemuroid::files::join;
using lemuroid::files::pathOf;

namespace app {

namespace {

std::string created(const std::string& folder) {
    std::error_code error;
    fs::create_directories(pathOf(folder), error);
    return folder;
}

} // namespace

DataFolder::DataFolder(std::string root) : path(std::move(root)) {
    created(path);
    created(bios());
    const char test = 0;
    const auto testFile = join(path, "write-test.tmp");
    if (!writeFile(testFile, &test, 1)) throw std::runtime_error("Can't write to the folder " + path);
    lemuroid::files::remove(testFile);
}

std::string DataFolder::bios() const { return join(path, "bios"); }
std::string DataFolder::saves(const std::string& system) const { return created(join(join(path, "saves"), system)); }
std::string DataFolder::states(const std::string& system) const { return created(join(join(path, "states"), system)); }
std::string DataFolder::cheats(const std::string& system) const { return created(join(join(path, "cheats"), system)); }
std::string DataFolder::previews(const std::string& core) const { return created(join(join(path, "state-previews"), core)); }
std::string DataFolder::screenshots() const { return created(join(path, "screenshots")); }
std::string DataFolder::logFile() const { return join(path, "log.txt"); }
std::string DataFolder::startFile() const { return join(path, "starting.txt"); }

std::string DataFolder::newCache() const {
    const auto cache = join(path, "cache");
    std::error_code error;
    fs::remove_all(pathOf(cache), error);
    return created(cache);
}

std::optional<std::vector<uint8_t>> readFile(const std::string& path) {
    std::ifstream file(pathOf(path), std::ios::binary | std::ios::ate);
    if (!file) return std::nullopt;
    const auto size = std::streamoff(file.tellg());
    if (size < 0) return std::nullopt;
    std::vector<uint8_t> data(static_cast<size_t>(size));
    file.seekg(0);
    if (size > 0 && !file.read(reinterpret_cast<char*>(data.data()), size)) return std::nullopt;
    return data;
}

bool writeFile(const std::string& path, const void* data, size_t size) {
    const auto temporary = path + ".tmp";
    {
        std::ofstream file(pathOf(temporary), std::ios::binary | std::ios::trunc);
        file.write(static_cast<const char*>(data), std::streamsize(size));
        file.close();
        if (file.fail()) {
            lemuroid::files::remove(temporary);
            return false;
        }
    }
    std::error_code error;
    fs::rename(pathOf(temporary), pathOf(path), error);
    if (error) lemuroid::files::remove(temporary);
    return !error;
}

std::vector<std::string> fileNames(const std::string& folder) {
    std::vector<std::string> names;
    std::error_code error;
    for (fs::directory_iterator item(pathOf(folder), error), end; !error && item != end; item.increment(error)) {
        const auto name = item->path().filename().u8string();
        names.emplace_back(name.begin(), name.end());
    }
    return names;
}

} // namespace app
