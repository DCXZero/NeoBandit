// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: CoreSavesBackup.kt.

#include "coresaves.h"
#include "../util/ascii.h"

#include <set>
#include <vector>

#include "../util/files.h"

namespace lemuroid::coresaves {

namespace {

const std::set<std::string> SKIPPED_FOLDERS = {"cache", "shaders", "shadercache", "textures", "screenshots"};

std::vector<std::string> split(const std::string& path) {
    std::vector<std::string> parts;
    size_t start = 0;
    while (true) {
        size_t slash = path.find('/', start);
        parts.push_back(path.substr(start, slash == std::string::npos ? std::string::npos : slash - start));
        if (slash == std::string::npos) return parts;
        start = slash + 1;
    }
}

bool startsWith(const std::string& text, const std::string& prefix) {
    return text.compare(0, prefix.size(), prefix) == 0;
}

/**
 * ^azahar/sdmc/nintendo 3ds/[^/]+/[^/]+/(title/[^/]+/[^/]+/data|extdata)(/|$): a 3DS save folder
 * (or something in one).
 */
bool isAzaharSave(const std::string& path) {
    auto parts = split(path);
    auto named = [&](size_t index) { return index < parts.size() && !parts[index].empty(); };
    if (parts.size() < 6 || parts[0] != "azahar" || parts[1] != "sdmc" || parts[2] != "nintendo 3ds") return false;
    if (!named(3) || !named(4)) return false;
    if (parts[5] == "extdata") return true;
    return parts[5] == "title" && named(6) && named(7) && parts.size() >= 9 && parts[8] == "data";
}

/** \.bak\d+$ */
bool hasBackupSuffix(const std::string& name) {
    size_t end = name.size();
    while (end > 0 && ascii::isDigit(name[end - 1])) end--;
    return end < name.size() && end >= 4 && name.compare(end - 4, 4, ".bak") == 0;
}

/** "azahar", "azahar/sdmc", ".../title/<high>/<low>"... on the way to the 3DS save folders. */
bool isAzaharParent(const std::string& path) {
    auto parts = split(path);
    if (parts[0] != "azahar") return false;
    if (parts.size() == 1) return true;
    if (parts[1] != "sdmc") return false;
    if (parts.size() == 2) return true;
    if (parts[2] != "nintendo 3ds") return false;
    if (parts.size() <= 5) return true;
    return parts[5] == "title" && parts.size() <= 8;
}

}

std::optional<std::string> ownedRoot(const std::string& coreId) {
    if (coreId == "PPSSPP") return std::string("psp");
    if (coreId == "CITRA") return std::string("azahar");
    return std::nullopt;
}

bool inScope(const std::string& path, const std::optional<std::string>& owned) {
    std::string top = files::lowercase(path.substr(0, path.find('/')));
    bool isFolder = path.find('/') != std::string::npos;
    if (owned) return isFolder && top == *owned;
    return !isFolder || (top != "psp" && top != "azahar");
}

bool isCoreSaveFolder(const std::string& path) {
    std::string lower = files::lowercase(path);
    for (const auto& part : split(lower)) {
        if (SKIPPED_FOLDERS.count(part)) return false;
    }
    if (lower == "psp") return true;
    if (startsWith(lower, "psp/")) return lower == "psp/savedata" || startsWith(lower, "psp/savedata/");
    if (startsWith(lower, "azahar")) return isAzaharSave(lower + "/") || isAzaharParent(lower);
    return true;
}

bool isCoreSave(const std::string& path, int64_t size) {
    if (size > MAX_FILE_BYTES) return false;
    std::string lower = files::lowercase(path);
    auto slash = lower.rfind('/');
    std::string name = slash == std::string::npos ? lower : lower.substr(slash + 1);
    if ((name.size() >= 4 && name.compare(name.size() - 4, 4, ".tmp") == 0) || hasBackupSuffix(name)) {
        return false;
    }
    // Lemuroid's own battery saves (and their backups) kept here while the Lemuroid-S folder
    // couldn't be reached: they move into the folder by themselves.
    if (slash == std::string::npos && name.find(".srm") != std::string::npos) return false;
    std::string parent = slash == std::string::npos ? std::string() : lower.substr(0, slash);
    if (!parent.empty() && !isCoreSaveFolder(parent)) return false;
    if (startsWith(lower, "psp/")) return startsWith(lower, "psp/savedata/");
    if (startsWith(lower, "azahar/")) return isAzaharSave(lower);
    return true;
}

bool isFileOrBackup(const std::string& name, const std::string& file) {
    return name == file || (startsWith(name, file + ".bak") && hasBackupSuffix(name));
}

int backupsToKeep(int64_t size) {
    if (size <= 5LL * 1024 * 1024) return 2;
    if (size <= 20LL * 1024 * 1024) return 1;
    return 0;
}

std::string stamp(int64_t size, int64_t modified) {
    return std::to_string(size) + "," + std::to_string(modified);
}

} // namespace lemuroid::coresaves
