// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "datafolder.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <thread>

#include "catalog/catalog.h"
#include "saves/saves.h"
#include "translate.h"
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

DataFolder::DataFolder(std::string root, std::string localFolder) : path(std::move(root)), local(std::move(localFolder)) {
    for (const auto& folder : {path, local}) {
        created(folder);
        const char test = 0;
        const auto testFile = join(folder, "write-test.tmp");
        if (!writeFile(testFile, &test, 1)) throw std::runtime_error(tl("NeoBandit can't write to %1").arg(QString::fromStdString(folder)).toStdString());
        lemuroid::files::remove(testFile);
    }
    created(bios());
}

void DataFolder::createRoms() const {
    std::error_code error;
    if (fs::exists(pathOf(roms()), error) || error) return;
    for (const auto& system : lemuroid::catalog::allSystems()) created(roms(system));
}

std::string DataFolder::roms() const { return join(path, "ROMS"); }

std::string DataFolder::roms(const lemuroid::catalog::GameSystem& system) const { return join(roms(), system.romFolder); }
std::string DataFolder::bios() const { return join(path, "bios"); }
std::string DataFolder::saves(const std::string& system) const { return created(join(join(path, "saves"), system)); }
std::string DataFolder::shaderCache(const std::string& coreId) const {
    const auto cache = lemuroid::saves::shaderCache(coreId);
    return cache ? join(saves("cores"), cache->folder) : std::string();
}

std::string DataFolder::states(const std::string& system) const { return created(join(join(path, "states"), system)); }
std::string DataFolder::cheats(const std::string& system) const { return created(join(join(path, "cheats"), system)); }
std::string DataFolder::previews(const std::string& core) const { return created(join(join(path, "state-previews"), core)); }
std::string DataFolder::ownCovers() const { return join(path, "custom-covers"); }
std::string DataFolder::logFile() const { return join(local, "log.txt"); }
std::string DataFolder::settingsFile() const { return join(path, "settings.ini"); }
std::string DataFolder::playedFile() const { return join(path, "playtime.json"); }
std::string DataFolder::libraryFile() const { return join(local, "games.sqlite"); }
std::string DataFolder::covers() const { return join(local, "covers"); }
std::string DataFolder::driveFile() const { return join(local, "drive.json"); }
std::string DataFolder::vulkanFile() const { return join(local, "vulkan-starts.txt"); }
std::string DataFolder::direct3DFile() const { return join(local, "direct3d-starts.txt"); }
std::string DataFolder::startFile() const { return join(local, "starting.txt"); }

std::string DataFolder::newCache() const {
    const auto cache = join(local, "cache");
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
    // OneDrive and antivirus programs hold a file for a moment after it changes.
    for (int attempt = 0; attempt < 10; attempt++) {
        fs::rename(pathOf(temporary), pathOf(path), error);
        if (!error) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    lemuroid::files::remove(temporary);
    return false;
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
