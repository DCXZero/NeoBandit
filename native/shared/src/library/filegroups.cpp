// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S, based on Lemuroid by Filippo Scognamiglio (StorageFilesMerger.kt).

#include "filegroups.h"

#include <algorithm>
#include <regex>
#include <set>

namespace lemuroid::filegroups {

namespace {

/** The extension as written (track lists are recognized in lowercase only, as before). */
std::string extensionOf(const std::string& name) {
    auto dot = name.rfind('.');
    return dot == std::string::npos ? std::string() : name.substr(dot + 1);
}

bool isTrackList(const std::string& name) {
    auto extension = extensionOf(name);
    return extension == "cue" || extension == "gdi";
}

bool isPlaylist(const std::string& name) {
    return extensionOf(name) == "m3u";
}

/** Lines split at "\n", "\r\n" or "\r". */
std::vector<std::string> lines(const std::string& text) {
    std::vector<std::string> result;
    std::string current;
    for (size_t i = 0; i < text.size(); i++) {
        char c = text[i];
        if (c == '\n' || c == '\r') {
            result.push_back(current);
            current.clear();
            if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n') i++;
        } else {
            current += c;
        }
    }
    if (!current.empty()) result.push_back(current);
    return result;
}

std::string trim(const std::string& text) {
    const char* spaces = " \t\n\r\f\v";
    auto begin = text.find_first_not_of(spaces);
    if (begin == std::string::npos) return {};
    auto end = text.find_last_not_of(spaces);
    return text.substr(begin, end - begin + 1);
}

std::vector<std::string> firstGroupMatches(const std::string& text, const std::regex& pattern) {
    std::vector<std::string> result;
    for (const auto& line : lines(text)) {
        std::smatch match;
        if (!std::regex_search(line, match, pattern)) continue;
        for (size_t group = 1; group < match.size(); group++) {
            if (match[group].matched && match[group].length() > 0) {
                result.push_back(match[group].str());
                break;
            }
        }
    }
    return result;
}

std::vector<std::string> tracksOf(const File& file) {
    if (!file.contents) return {};
    return extensionOf(file.name) == "gdi" ? gdiTracks(*file.contents) : cueTracks(*file.contents);
}

/** The files and what's merged into each, in the files' order. */
struct Entries {
    std::vector<size_t> order;
    std::vector<std::optional<std::vector<size_t>>> data; // by file index; nothing: removed

    bool has(size_t index) const { return data[index].has_value(); }
};

/** Present files whose name is one of [names], in order. */
std::vector<size_t> named(const Entries& entries, const std::vector<File>& files, const std::set<std::string>& names) {
    std::vector<size_t> result;
    for (size_t index : entries.order) {
        if (entries.has(index) && names.count(files[index].name)) result.push_back(index);
    }
    return result;
}

void appendWithData(Entries& entries, size_t target, const std::vector<size_t>& sources) {
    std::vector<size_t> added;
    for (size_t source : sources) {
        added.push_back(source);
        for (size_t data : *entries.data[source]) added.push_back(data);
    }
    entries.data[target]->insert(entries.data[target]->end(), added.begin(), added.end());
}

std::set<std::string> namesOf(const std::vector<File>& files, const std::vector<size_t>& indexes) {
    std::set<std::string> names;
    for (size_t index : indexes) names.insert(files[index].name);
    return names;
}

} // namespace

bool isListFile(const std::string& name) {
    return isTrackList(name) || isPlaylist(name);
}

std::vector<std::string> cueTracks(const std::string& text) {
    static const std::regex pattern("FILE \"(.*)\"");
    return firstGroupMatches(text, pattern);
}

std::vector<std::string> gdiTracks(const std::string& text) {
    static const std::regex pattern(R"re(^\s*\d+\s+\d+\s+\d+\s+\d+\s+(?:"([^"]+)"|(\S+)))re");
    return firstGroupMatches(text, pattern);
}

std::vector<std::string> m3uEntries(const std::string& text) {
    std::vector<std::string> result;
    for (const auto& rawLine : lines(text)) {
        std::string line = trim(rawLine);
        if (line.rfind("\xEF\xBB\xBF", 0) == 0) line = line.substr(3); // byte order mark
        if (line.empty() || line[0] == '#') continue;
        line = trim(line.substr(0, line.find('|')));
        auto slash = line.find_last_of("/\\");
        if (slash != std::string::npos) line = line.substr(slash + 1);
        if (!line.empty()) result.push_back(line);
    }
    return result;
}

std::vector<Group> merge(const std::vector<File>& files) {
    Entries entries;
    entries.data.assign(files.size(), std::vector<size_t>());
    for (size_t i = 0; i < files.size(); i++) entries.order.push_back(i);

    // Track lists take their tracks.
    std::vector<size_t> merged;
    for (size_t index : entries.order) {
        if (!entries.has(index) || !isTrackList(files[index].name)) continue;
        auto tracksList = tracksOf(files[index]);
        auto tracks = named(entries, files, std::set<std::string>(tracksList.begin(), tracksList.end()));
        appendWithData(entries, index, tracks);
        merged.insert(merged.end(), tracks.begin(), tracks.end());
    }
    for (size_t index : merged) entries.data[index].reset();

    // A track list must list exactly the tracks it got.
    std::vector<size_t> invalid;
    for (size_t index : entries.order) {
        if (!entries.has(index) || !isTrackList(files[index].name)) continue;
        auto tracksList = tracksOf(files[index]);
        if (std::set<std::string>(tracksList.begin(), tracksList.end()) != namesOf(files, *entries.data[index])) {
            invalid.push_back(index);
        }
    }
    for (size_t index : invalid) entries.data[index].reset();

    // Playlists take their discs when every one is there.
    merged.clear();
    for (size_t index : entries.order) {
        if (!entries.has(index) || !isPlaylist(files[index].name)) continue;
        auto list = files[index].contents ? m3uEntries(*files[index].contents) : std::vector<std::string>();
        std::set<std::string> wanted(list.begin(), list.end());
        auto discs = named(entries, files, wanted);
        if (list.empty() || namesOf(files, discs) != wanted) continue;
        appendWithData(entries, index, discs);
        merged.insert(merged.end(), discs.begin(), discs.end());
    }
    for (size_t index : merged) entries.data[index].reset();

    // Playlists that took nothing aren't games.
    for (size_t index : entries.order) {
        if (entries.has(index) && isPlaylist(files[index].name) && entries.data[index]->empty()) entries.data[index].reset();
    }

    std::vector<Group> groups;
    for (size_t index : entries.order) {
        if (entries.has(index)) groups.push_back(Group{index, *entries.data[index]});
    }
    return groups;
}

} // namespace lemuroid::filegroups
