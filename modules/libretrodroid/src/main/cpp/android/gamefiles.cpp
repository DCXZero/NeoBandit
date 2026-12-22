/*
 *     Copyright (C) 2019  Filippo Scognamiglio
 *
 *     This program is free software: you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation, either version 3 of the License, or
 *     (at your option) any later version.
 *
 *     This program is distributed in the hope that it will be useful,
 *     but WITHOUT ANY WARRANTY; without even the implied warranty of
 *     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *     GNU General Public License for more details.
 *
 *     You should have received a copy of the GNU General Public License
 *     along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <cstdlib>
#include <dirent.h>
#include <fcntl.h>
#include <stdexcept>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/system_properties.h>
#include <unistd.h>
#include <linux/memfd.h>

#include "gamefiles.h"
#include "../core/libretrodroid.h"
#include "../core/environment.h"
#include "../core/log.h"
#include "../core/utils/utils.h"
#include "utils/zipreader.h"
#include "vfs/vfs.h"

namespace libretrodroid {

// Game files handed to a core through named links. They stay open for the whole game session.
static std::vector<VFSFile> linkedGameFiles;

static std::string extractedDirectoryFor(const std::string& linkDirectory);
static void clearLinkDirectory(const std::string& linkDirectory);
static std::string linkGameFiles(std::vector<VFSFile>& files, const std::string& linkDirectory);
static bool unpackToMemoryFile(int zipFd, const std::string& entryName, const std::string& romName, const std::string& linkPath);

/**
 * Lemuroid-S: the single way games are loaded. The app opens every game file through Android's
 * folder access (Storage Access Framework) and hands over file descriptors; nothing is copied:
 *  - cores that take the game's contents (most cartridge systems) get them read from the descriptor;
 *  - cores that open files themselves through the libretro VFS get virtual paths;
 *  - cores that need a real file path get one: a named link to the open descriptor
 *    (<linkDirectory>/<real name> -> /proc/self/fd/N), so they see the original file name.
 *    If a link can't be opened, the file is copied there instead.
 */
void GameFiles::load(
    std::vector<VFSFile> virtualFiles,
    const std::string& linkDirectory,
    const std::string& archiveEntry,
    const std::string& contentUri,
    bool useVirtualFileSystem
) {
    LOGD("Performing libretrodroid loadGameFromVirtualFiles");
    // The core stays loaded until this ends, also when the player leaves in the middle.
    auto loading = LibretroDroid::getInstance().lockLoading();
    struct retro_system_info system_info = LibretroDroid::getInstance().getSystemInfo();

    if (virtualFiles.empty()) {
        LOGE("Calling GameFiles::load without any file.");
        throw std::runtime_error("Calling GameFiles::load without any file.");
    }

    // Links and unpacked files from the previous game are no longer needed.
    std::string extractedDirectory = extractedDirectoryFor(linkDirectory);
    clearLinkDirectory(linkDirectory);
    clearLinkDirectory(extractedDirectory);

    bool singleFile = virtualFiles.size() == 1;

    // A ROM inside a zip (the zip is the only file; [archiveEntry] is the ROM's name in it).
    if (!archiveEntry.empty() && singleFile && !Utils::hasExtension(system_info.valid_extensions, "zip")) {
        std::string romName = archiveEntry.substr(archiveEntry.find_last_of('/') + 1);
        std::string virtualDirectory = virtualFiles[0].getFileName();
        virtualDirectory = virtualDirectory.substr(0, virtualDirectory.find_last_of('/') + 1);

        struct retro_game_info game_info {};
        game_info.meta = nullptr;
        if (!system_info.need_fullpath) {
            LOGI("Loading zipped game from memory");
            struct Utils::ReadResult file = ZipReader::readEntry(virtualFiles[0].getFD(), archiveEntry);
            game_info.path = Utils::cloneToCString(virtualDirectory + romName);
            game_info.data = file.data;
            game_info.size = file.size;
        } else {
            // The core needs a real file and can't read zips (Genesis Plus GX, PicoDrive): unpack it
            // into an in-memory file (nothing written to storage) and give the core a named link to
            // it. Only if the system has no in-memory files, unpack to a temporary file instead
            // (deleted when the next game starts).
            LOGI("Unpacking zipped game for a core that needs a file");
            mkdir(linkDirectory.c_str(), 0700);
            std::string path = linkDirectory + "/" + romName;
            if (!unpackToMemoryFile(virtualFiles[0].getFD(), archiveEntry, romName, path)) {
                LOGW("Unpacking %s to a temporary file", romName.c_str());
                unlink(path.c_str());
                mkdir(extractedDirectory.c_str(), 0700);
                path = extractedDirectory + "/" + romName;
                if (!ZipReader::extractEntry(virtualFiles[0].getFD(), archiveEntry, path)) {
                    throw std::runtime_error("Cannot unpack game");
                }
            }
            game_info.path = Utils::cloneToCString(path);
            game_info.data = nullptr;
            game_info.size = 0;
        }

        LibretroDroid::getInstance().loadGame(game_info);
        return;
    }
    bool readContents = !system_info.need_fullpath && singleFile;
    // Lemuroid-S: the VFS can be on only for saves in a saf:// folder (MAME 2003-Plus): the game is
    // then still given through file links.
    bool useVFS = !readContents && useVirtualFileSystem && Environment::getInstance().isVirtualFileSystemEnabled();

    struct retro_game_info game_info {};
    game_info.meta = nullptr;
    game_info.data = nullptr;
    game_info.size = 0;

    if (readContents) {
        LOGI("Loading game from memory");
        game_info.path = Utils::cloneToCString(virtualFiles[0].getFileName());
        struct Utils::ReadResult file = Utils::readFileDescriptorContents(virtualFiles[0].getFD());
        game_info.data = file.data;
        game_info.size = file.size;
    } else if (useVFS) {
        // Through Android's folder access (saf:// path) when possible: the core then also finds the
        // files next to the game (.bin tracks, parent romsets...). Otherwise the handed-over files.
        std::string safPath = contentUri.empty() ? "" : VFS::safPathForContentUri(contentUri);
        LOGI("Loading game through the virtual file system%s", safPath.empty() ? "" : " (folder access)");
        game_info.path = Utils::cloneToCString(safPath.empty() ? virtualFiles[0].getFileName() : safPath);
        VFS::getInstance().initialize(std::move(virtualFiles));
    } else {
        LOGI("Loading game through file links");
        game_info.path = Utils::cloneToCString(linkGameFiles(virtualFiles, linkDirectory));
        if (!system_info.need_fullpath) {
            struct Utils::ReadResult file = Utils::readFileDescriptorContents(virtualFiles[0].getFD());
            game_info.data = file.data;
            game_info.size = file.size;
        }
        linkedGameFiles = std::move(virtualFiles);
    }

    LibretroDroid::getInstance().loadGame(game_info);
}

static constexpr uint64_t MAX_MEMORY_FILE_SIZE = 64ull * 1024 * 1024;

/** Lemuroid-S: unpacked or copied game files go in "extracted", next to the "game-links" folder. */
static std::string extractedDirectoryFor(const std::string& linkDirectory) {
    size_t slash = linkDirectory.find_last_of('/');
    std::string parent = slash == std::string::npos ? "." : linkDirectory.substr(0, slash);
    return parent + "/extracted";
}

/**
 * Lemuroid-S: memfd_create is only on the app seccomp allow list from Android 11 (API 30); on older
 * releases the call can kill the process with SIGSYS instead of failing, so it isn't tried there.
 */
static bool memoryFilesSupported() {
    static const bool supported = [] {
        char value[PROP_VALUE_MAX] = {0};
        if (__system_property_get("ro.build.version.sdk", value) <= 0) return false;
        return atoi(value) >= 30;
    }();
    return supported;
}

static bool unpackToMemoryFile(
    int zipFd,
    const std::string& entryName,
    const std::string& romName,
    const std::string& linkPath
) {
#ifdef __NR_memfd_create
    if (!memoryFilesSupported()) return false;
    // Big files (e.g. zipped disc images) would take too much memory on weak phones.
    if (ZipReader::entrySize(zipFd, entryName) > MAX_MEMORY_FILE_SIZE) return false;
    int memoryFd = static_cast<int>(syscall(__NR_memfd_create, romName.c_str(), MFD_CLOEXEC));
    if (memoryFd < 0) return false;
    try {
        ZipReader::extractEntryToDescriptor(zipFd, entryName, memoryFd);
    } catch (...) {
        close(memoryFd);
        throw;
    }
    std::string target = "/proc/self/fd/" + std::to_string(memoryFd);
    bool linked = symlink(target.c_str(), linkPath.c_str()) == 0;
    if (linked) {
        int test = open(linkPath.c_str(), O_RDONLY);
        linked = test >= 0;
        if (test >= 0) close(test);
    }
    if (!linked) {
        close(memoryFd);
        return false;
    }
    // Kept open (and so alive) for the whole game session.
    linkedGameFiles.emplace_back(VFSFile(linkPath, memoryFd));
    return true;
#else
    return false;
#endif
}

static void clearLinkDirectory(const std::string& linkDirectory) {
    if (DIR* dir = opendir(linkDirectory.c_str())) {
        while (struct dirent* entry = readdir(dir)) {
            std::string name = entry->d_name;
            if (name == "." || name == "..") continue;
            unlink((linkDirectory + "/" + name).c_str());
        }
        closedir(dir);
    }
}

static std::string linkGameFiles(std::vector<VFSFile>& files, const std::string& linkDirectory) {
    mkdir(linkDirectory.c_str(), 0700);

    auto nameOf = [](const VFSFile& file) {
        const std::string& virtualPath = file.getFileName();
        return virtualPath.substr(virtualPath.find_last_of('/') + 1);
    };

    // Named links to the open files (no copy). Files that belong together (e.g. .cue + .bin) must
    // sit in one folder, so if any link can't be opened, all files are copied instead.
    bool allLinked = true;
    for (auto& file : files) {
        std::string linkPath = linkDirectory + "/" + nameOf(file);
        std::string target = "/proc/self/fd/" + std::to_string(file.getFD());
        bool linked = symlink(target.c_str(), linkPath.c_str()) == 0;
        if (linked) {
            int test = open(linkPath.c_str(), O_RDONLY);
            linked = test >= 0;
            if (test >= 0) close(test);
        }
        if (!linked) {
            allLinked = false;
            break;
        }
    }
    if (allLinked) return linkDirectory + "/" + nameOf(files[0]);

    LOGW("Cannot link game files, copying them instead");
    clearLinkDirectory(linkDirectory);
    std::string extractedDirectory = extractedDirectoryFor(linkDirectory);
    mkdir(extractedDirectory.c_str(), 0700);
    for (auto& file : files) {
        std::string path = extractedDirectory + "/" + nameOf(file);
        if (!Utils::copyFileDescriptorToPath(file.getFD(), path)) {
            throw std::runtime_error("Cannot prepare game file " + nameOf(file));
        }
    }
    return extractedDirectory + "/" + nameOf(files[0]);
}

void GameFiles::release() {
    auto loading = LibretroDroid::getInstance().lockLoading();
    linkedGameFiles.clear();
    VFS::getInstance().deinitialize();
}

} // namespace libretrodroid
