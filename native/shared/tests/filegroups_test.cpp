// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "library/filegroups.h"

using namespace lemuroid::filegroups;

TEST_CASE("Track list parsers") {
    CHECK(cueTracks("FILE \"Game (Track 1).bin\" BINARY\r\n  TRACK 01 MODE2/2352\r\nFILE \"Game (Track 2).bin\" BINARY\n") ==
          std::vector<std::string>{"Game (Track 1).bin", "Game (Track 2).bin"});
    CHECK(gdiTracks("3\n1 0 4 2352 track01.bin 0\n2 600 0 2352 \"track 02.raw\" 0\n") ==
          std::vector<std::string>{"track01.bin", "track 02.raw"});
    CHECK(m3uEntries("\xEF\xBB\xBF#EXTM3U\n\n discs/Game (Disc 1).chd|Disc 1 \nC:\\x\\Game (Disc 2).chd\n") ==
          std::vector<std::string>{"Game (Disc 1).chd", "Game (Disc 2).chd"});
}

TEST_CASE("Merges cue + bins and m3u + discs") {
    std::vector<File> files = {
        {"Game.m3u", "Game (Disc 1).cue\nGame (Disc 2).cue\n"},
        {"Game (Disc 1).cue", "FILE \"Game (Disc 1).bin\" BINARY"},
        {"Game (Disc 1).bin", {}},
        {"Game (Disc 2).cue", "FILE \"Game (Disc 2).bin\" BINARY"},
        {"Game (Disc 2).bin", {}},
        {"Other.nes", {}},
    };
    auto groups = merge(files);
    REQUIRE(groups.size() == 2);
    CHECK(groups[0].primary == 0);
    CHECK(groups[0].data == std::vector<size_t>{1, 2, 3, 4});
    CHECK(groups[1].primary == 5);
    CHECK(groups[1].data.empty());
}

TEST_CASE("Incomplete track list is dropped; incomplete playlist leaves its discs") {
    std::vector<File> files = {
        {"A.cue", "FILE \"A1.bin\" BINARY\nFILE \"A2.bin\" BINARY"},
        {"A1.bin", {}},
        {"P.m3u", "D1.chd\nD2.chd"},
        {"D1.chd", {}},
        {"Unreadable.m3u", {}},
    };
    auto groups = merge(files);
    REQUIRE(groups.size() == 1);
    CHECK(groups[0].primary == 3);
}
