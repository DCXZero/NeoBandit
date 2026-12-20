// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S, based on Lemuroid by Filippo Scognamiglio (StorageFilesMerger.kt).

#ifndef LEMUROID_SHARED_FILEGROUPS_H
#define LEMUROID_SHARED_FILEGROUPS_H

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

/**
 * Groups the files that belong to one game: a .cue or Dreamcast .gdi with its tracks, and an .m3u
 * playlist with its discs (and their tracks).
 */
namespace lemuroid::filegroups {

struct File {
    std::string name;
    /** The text of a track list or playlist (see isListFile); nothing when it can't be read. */
    std::optional<std::string> contents;
};

struct Group {
    /** Index of the game's main file in the files given. */
    size_t primary;
    /** Indexes of the files that come with it. */
    std::vector<size_t> data;
};

/** True for the files whose contents merge() needs: .cue, .gdi and .m3u. */
bool isListFile(const std::string& name);

/** Track files listed by a .cue (FILE "name"). */
std::vector<std::string> cueTracks(const std::string& text);

/** Track files listed by a Dreamcast .gdi ("1 0 4 2352 track01.bin 0"). */
std::vector<std::string> gdiTracks(const std::string& text);

/** File names listed by an .m3u, without comments ("#EXTM3U"), blank lines, folders or "|label". */
std::vector<std::string> m3uEntries(const std::string& text);

/**
 * The games among the files, in the files' order. A track list is kept only when it lists exactly
 * the tracks that are there. A playlist is merged only when every disc it lists is there;
 * otherwise only the .m3u is dropped and its discs stay as games of their own.
 */
std::vector<Group> merge(const std::vector<File>& files);

} // namespace lemuroid::filegroups

#endif //LEMUROID_SHARED_FILEGROUPS_H
