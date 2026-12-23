// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "library/covers.h"

using namespace lemuroid::covers;

TEST_CASE("covers: names of the same game have the same key") {
    CHECK(titleKey("Legend of Zelda, The - Majora's Mask 3D (USA) (En,Fr,Es) (Rev 1)") == titleKey("The Legend of Zelda: Majora's Mask 3D"));
    CHECK(titleKey("Pok\xC3\xA9mon - Emerald Version (USA, Europe)") == titleKey("Pokemon Emerald (U) [!]"));
    CHECK(titleKey("Final Fantasy VII") == titleKey("Final Fantasy 7"));
    CHECK(titleKey("Tom & Jerry") == titleKey("Tom _ Jerry"));
    CHECK(titleKey("Mega Man X") != titleKey("Mega Man 10"));
    CHECK(titleKey("Mario Kart 7") != titleKey("Mario Kart 8"));
    CHECK(titleKey("\xE3\x82\xBC\xE3\x83\xAB\xE3\x83\x80") != titleKey("\xE3\x83\x9E\xE3\x83\xAA\xE3\x82\xAA"));
    CHECK(titleKey("The") == "the");
    CHECK(titleKey("(USA)").empty());
}

TEST_CASE("covers: the closest one libretro has") {
    CoverList list(
        "#n64\n"
        "Mario Kart 64 (Europe)\nMario Kart 64 (Japan)\nMario Kart 64 (USA)\nMario Kart 64 (USA) (Demo) (Kiosk)\n"
        "Quake (USA)\tQuake 64 (USA)\n"
        "#fbneo\n"
        "Karnov's Revenge _ Fighter's History Dynamite\nTom _ Jerry\nPang (set 2)\t\tS\nQix II\tQix 2\tS\n"
        "#mame2003plus\n"
        "1942 (set 1)\nJerry\nPang\nQix\t\tT\n"
        "#gb\n"
        "#gbc\n"
        "Tetris DX (World)");
    const std::string n64 = "Nintendo - Nintendo 64";
    CHECK(list.find("n64", {"Mario Kart 64 (USA) (Rev 1)"}) == Cover{n64, "Mario Kart 64 (USA)"});
    CHECK(list.find("n64", {"Mario Kart 64 (Spain)"}) == Cover{n64, "Mario Kart 64 (Europe)"});
    CHECK(list.find("n64", {"Mario Kart 64 (Korea)"}) == Cover{n64, "Mario Kart 64 (Japan)"});
    CHECK(list.find("n64", {"Mario Kart 64 (J) [!]"}) == Cover{n64, "Mario Kart 64 (Japan)"});
    CHECK(list.find("n64", {"mario kart 64"}) == Cover{n64, "Mario Kart 64 (USA)"});
    CHECK(list.find("n64", {"Mario Kart 64 (USA) (Demo)"}) == Cover{n64, "Mario Kart 64 (USA)"});
    CHECK(list.find("n64", {"Unknown", "Mario Kart 64 (Europe)"}) == Cover{n64, "Mario Kart 64 (Europe)"});
    CHECK(list.find("n64", {"Quake (Europe)"}) == Cover{n64, "Quake 64 (USA)"});
    CHECK_FALSE(list.find("n64", {"Mario Kart"}));
    CHECK_FALSE(list.find("n64", {""}));
    CHECK_FALSE(list.find("nes", {"Mario Kart 64 (USA)"}));
    CHECK(list.find("fbneo", {"Fighter's History Dynamite (bootleg)"})->name == "Karnov's Revenge _ Fighter's History Dynamite");
    CHECK(list.find("fbneo", {"1942 (Revision B)"}) == Cover{"MAME", "1942 (set 1)"});
    CHECK(list.find("fbneo", {"Jerry"}) == Cover{"MAME", "Jerry"});
    // Another system's cover before a picture of the game.
    CHECK(list.find("fbneo", {"Pang (set 1)"}) == Cover{"MAME", "Pang"});
    CHECK(list.find("fbneo", {"Qix 2"}) == Cover{"FBNeo - Arcade Games", "Qix 2", "Named_Snaps"});
    CHECK(list.find("fbneo", {"Qix"}) == Cover{"MAME", "Qix", "Named_Titles"});
    CHECK(list.find("gb", {"Tetris DX (World)"}) == Cover{"Nintendo - Game Boy Color", "Tetris DX (World)"});
}

TEST_CASE("covers: a damaged list finds nothing") {
    CHECK_FALSE(CoverList("").find("n64", {"Quake"}));
    CHECK_FALSE(CoverList("#n64").find("n64", {"Quake"}));
    CHECK_FALSE(CoverList("no systems\n").find("n64", {"Quake"}));
    CHECK_FALSE(CoverList("#n64\n\n\t\n(USA)\n").find("n64", {"Quake"}));
}
