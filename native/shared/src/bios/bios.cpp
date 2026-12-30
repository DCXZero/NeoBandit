// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit, based on Lemuroid by Filippo Scognamiglio (BiosManager.kt).

#include "bios.h"
#include "../util/ascii.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <unordered_map>

#include "util/files.h"

namespace lemuroid::bios {

namespace {

int64_t normalizeTimestamp(int64_t timestampMs) {
    return (timestampMs / 1000) * 1000;
}

std::string baseName(const std::string& path) {
    size_t slash = path.find_last_of('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

const std::unordered_map<std::string, size_t>& crcLookup() {
    static const auto lookup = [] {
        std::unordered_map<std::string, size_t> result;
        const auto& all = supportedBios();
        for (size_t i = 0; i < all.size(); i++) {
            if (all[i].externalCRC32) result.emplace(files::lowercase(*all[i].externalCRC32), i);
        }
        return result;
    }();
    return lookup;
}

// BIOS filenames are standard, so every BIOS is also found by name (case-insensitive). None of these
// names is a game in the database. A later entry with the same name wins, as in the original map.
const std::unordered_map<std::string, size_t>& nameLookup() {
    static const auto lookup = [] {
        std::unordered_map<std::string, size_t> result;
        const auto& all = supportedBios();
        for (size_t i = 0; i < all.size(); i++) {
            std::vector<std::string> names { baseName(all[i].libretroFileName) };
            if (all[i].externalName) names.push_back(*all[i].externalName);
            names.insert(names.end(), all[i].aliases.begin(), all[i].aliases.end());
            for (const auto& name : names) result[files::lowercase(name)] = i;
        }
        return result;
    }();
    return lookup;
}

std::optional<size_t> findByName(const std::string& name, int64_t size) {
    auto found = nameLookup().find(files::lowercase(name));
    if (found == nameLookup().end()) return std::nullopt;
    const auto& sizes = supportedBios()[found->second].sizes;
    if (sizes && std::find(sizes->begin(), sizes->end(), size) == sizes->end()) return std::nullopt;
    return found->second;
}

bool hasCrc(const std::string& path, const std::optional<std::string>& crc) {
    if (!crc) return true;
    auto actual = files::crc32Of(path);
    return actual && files::crcToHex(*actual) == files::lowercase(*crc);
}

} // namespace

std::optional<Match> find(const std::string& name, int64_t size, const std::optional<std::string>& crc) {
    if (crc) {
        auto found = crcLookup().find(files::lowercase(*crc));
        if (found != crcLookup().end()) return Match { found->second, true };
    }
    if (auto index = findByName(name, size)) return Match { *index, false };
    return std::nullopt;
}

bool isKnownBiosName(const std::string& name, int64_t size) {
    return findByName(name, size).has_value();
}

std::vector<std::string> titleLabels(const std::string& title) {
    // \(([A-Za-z]+)\)
    std::vector<std::string> labels;
    size_t at = 0;
    while ((at = title.find('(', at)) != std::string::npos) {
        size_t end = at + 1;
        while (end < title.size() && ascii::isAlpha(title[end])) end++;
        if (end > at + 1 && end < title.size() && title[end] == ')') {
            labels.push_back(title.substr(at + 1, end - at - 1));
            at = end + 1;
        } else {
            at++;
        }
    }
    return labels;
}

std::vector<std::string> missingBiosFiles(
    const catalog::SystemCoreConfig& core,
    const std::string& gameTitle,
    const std::string& systemDirectory
) {
    // Labels in the title, e.g. "(Europe)" -> "Europe", in order, without repeats.
    std::vector<std::string> labels;
    for (const auto& label : titleLabels(gameTitle)) {
        if (std::find(labels.begin(), labels.end(), label) == labels.end()) labels.push_back(label);
    }

    std::vector<std::string> regional;
    for (const auto& label : labels) {
        for (const auto& bios : core.regionalBIOSFiles) {
            if (bios.region == label) regional.push_back(bios.file);
        }
    }
    if (regional.empty()) {
        for (const auto& bios : core.regionalBIOSFiles) regional.push_back(bios.file);
    }

    std::vector<std::string> needed = core.requiredBIOSFiles;
    needed.insert(needed.end(), regional.begin(), regional.end());

    std::vector<std::string> missing;
    for (const auto& file : needed) {
        if (!files::exists(files::join(systemDirectory, file))) missing.push_back(file);
    }
    return missing;
}

std::vector<Listed> listed(const std::string& systemDirectory) {
    std::vector<Listed> result;
    std::unordered_map<std::string, size_t> groups;
    const auto& all = supportedBios();
    for (size_t i = 0; i < all.size(); i++) {
        const bool found = files::exists(files::join(systemDirectory, all[i].libretroFileName));
        if (!all[i].group.empty()) {
            const auto [group, first] = groups.emplace(all[i].group, result.size());
            if (!first) {
                result[group->second].found |= found;
                continue;
            }
        }
        result.push_back({i, found});
    }
    std::ranges::stable_partition(result, [](const Listed& one) { return !one.found; });
    return result;
}

std::vector<NeededFile> neededFiles(const std::vector<CheckedGame>& games, const std::string& systemDirectory) {
    std::vector<NeededFile> result;
    const auto count = [&](const std::string& system, const std::string& file, Need need) {
        for (auto& one : result) {
            if (one.system != system || one.file != file) continue;
            one.games++;
            return;
        }
        result.push_back({system, file, need, 1});
    };
    const auto there = listed(systemDirectory);
    const auto& all = supportedBios();
    for (const auto& game : games) {
        const auto* system = catalog::findSystemByDbName(game.system);
        if (system == nullptr) continue;
        if (!game.missingArcadeBios.empty()) count(game.system, game.missingArcadeBios, Need::Required);
        const auto core = std::ranges::find(system->cores, game.coreId, &catalog::SystemCoreConfig::coreId);
        if (core != system->cores.end()) {
            for (const auto& file : missingBiosFiles(*core, game.title, systemDirectory)) count(game.system, file, Need::Required);
        }
        // "PS1 Japan" is only for its region's games, or for those of no known region.
        std::string regions;
        for (const auto& label : titleLabels(game.title)) if (label == "Japan" || label == "USA" || label == "Europe") regions += label;
        for (const auto& one : there) {
            const auto& bios = all[one.index];
            if (one.found || bios.need != Need::Recommended || bios.systemId != system->id) continue;
            const auto region = bios.group.starts_with("PS1 ") ? bios.group.substr(4) : "";
            if (!region.empty() && !regions.empty() && regions.find(region) == std::string::npos) continue;
            count(game.system, bios.displayName(), Need::Recommended);
        }
    }
    const auto& systems = catalog::allSystems();
    const auto place = [&](const NeededFile& one) {
        const auto system = std::ranges::find(systems, one.system, &catalog::GameSystem::dbName);
        return std::pair(one.need, system - systems.begin());
    };
    std::ranges::stable_sort(result, {}, place);
    return result;
}

void deleteBiosBefore(const std::string& systemDirectory, int64_t timestampMs) {
    for (const auto& bios : supportedBios()) {
        std::string path = files::join(systemDirectory, bios.libretroFileName);
        if (files::modifiedTimeMs(path) < normalizeTimestamp(timestampMs)) files::remove(path);
    }
}

std::optional<std::string> planImport(const std::string& systemDirectory, const Match& match, int64_t timestampMs) {
    const auto& bios = supportedBios()[match.index];
    std::string path = files::join(systemDirectory, bios.libretroFileName);
    bool present = files::exists(path);
    // A copy taken by name alone gives way to a file whose checksum matches.
    bool replaceUnverified = match.byCrc && present && !hasCrc(path, bios.externalCRC32);
    if (!replaceUnverified && present && files::setModifiedTimeMs(path, normalizeTimestamp(timestampMs))) {
        return std::nullopt;
    }
    return path;
}

namespace {

bool sameContents(const std::filesystem::path& one, const std::filesystem::path& other) {
    std::error_code error;
    const auto size = std::filesystem::file_size(one, error);
    if (error || size != std::filesystem::file_size(other, error) || error) return false;
    std::ifstream first(one, std::ios::binary), second(other, std::ios::binary);
    std::array<char, 1 << 14> here, there;
    for (std::uintmax_t left = size; left > 0;) {
        const auto part = std::streamsize(std::min<std::uintmax_t>(left, here.size()));
        if (!first.read(here.data(), part) || !second.read(there.data(), part) || std::memcmp(here.data(), there.data(), size_t(part)) != 0) return false;
        left -= std::uintmax_t(part);
    }
    return first.is_open() && second.is_open();
}

std::string utf8(const std::filesystem::path& path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

} // namespace

Tidied tidy(const std::string& systemDirectory) {
    namespace fs = std::filesystem;
    Tidied result;
    const auto root = files::pathOf(systemDirectory);
    std::vector<fs::path> found, folders;
    std::error_code error;
    // Links aren't followed, nor touched: what they lead to may be the only copy.
    for (fs::recursive_directory_iterator walk(root, fs::directory_options::skip_permission_denied, error), end; !error && walk != end; walk.increment(error)) {
        std::error_code unknown;
        const auto status = walk->symlink_status(unknown);
        if (fs::is_directory(status)) folders.push_back(walk->path());
        else if (fs::is_regular_file(status)) found.push_back(walk->path());
    }
    // Always the same one of several copies.
    std::sort(found.begin(), found.end());
    for (const auto& path : found) {
        const auto name = utf8(path.filename());
        const auto size = fs::file_size(path, error);
        const auto index = error ? std::nullopt : findByName(name, int64_t(size));
        if (!index) continue;
        const auto place = files::pathOf(files::join(systemDirectory, supportedBios()[*index].libretroFileName));
        if (path == place) continue;
        const auto status = fs::symlink_status(place, error);
        if (status.type() == fs::file_type::not_found) {
            fs::create_directories(place.parent_path(), error);
            fs::rename(path, place, error);
            if (!error) result.moved.push_back(name);
        // "SCPH5501.BIN" is the file itself where capitals don't count.
        } else if (fs::is_regular_file(status) && !fs::equivalent(path, place, error) && !error && sameContents(path, place)) {
            if (fs::remove(path, error)) result.removed.push_back(name);
        }
    }
    // The ones inside first.
    std::sort(folders.begin(), folders.end(), [](const auto& one, const auto& other) { return one.native().size() > other.native().size(); });
    // Only empty ones can be removed like this.
    for (const auto& folder : folders) fs::remove(folder, error);
    return result;
}

} // namespace lemuroid::bios
