// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

/**
 * The app's files, in one folder laid out as Lemuroid-S's on Android (bios, saves/<system>,
 * states/<system>), so that folder can be copied from a phone and back. Paths are UTF-8.
 */
namespace app {

class DataFolder {
public:
    /** Creates what's missing in [root]. Throws if it can't be written to. */
    explicit DataFolder(std::string root);

    const std::string& root() const { return path; }
    std::string bios() const;
    /** saves/<system>, created. */
    std::string saves(const std::string& system) const;
    /** states/<system>, created. */
    std::string states(const std::string& system) const;
    /** cheats/<system>, created. */
    std::string cheats(const std::string& system) const;
    /** The pictures of the save states: state-previews/<core>, created. */
    std::string previews(const std::string& core) const;
    /** screenshots, created. */
    std::string screenshots() const;
    /** An empty folder for a game taken out of its zip. */
    std::string newCache() const;
    std::string logFile() const;
    /** Says that a game is starting from its autosave (see Session). */
    std::string startFile() const;

private:
    std::string path;
};

std::optional<std::vector<uint8_t>> readFile(const std::string& path);

/** Replaces the file in one go: a crash or a full disk leaves the old one. */
bool writeFile(const std::string& path, const void* data, size_t size);

/** The names of the files in a folder. */
std::vector<std::string> fileNames(const std::string& folder);

} // namespace app
