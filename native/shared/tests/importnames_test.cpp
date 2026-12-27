// SPDX-License-Identifier: GPL-3.0-or-later
#include "doctest.h"

#include "saves/importnames.h"

using namespace lemuroid::saves;

TEST_CASE("Imported saves: what each file is") {
    CHECK(importKind("Game.srm") == ImportKind::Battery);
    CHECK(importKind("Game.SAV") == ImportKind::Battery);
    for (const auto* name : {"Game.state", "Game.state12", "Game.state.auto", "Game.gba.slot1", "Game.state1.metadata", "Game.state.auto.metadata"}) {
        CAPTURE(name);
        CHECK(importKind(name) == ImportKind::State);
    }
    for (const auto* name : {"Game.stat", "Game.state1.png", "Game.srm.bak1", "Game.gba", "Game", "Game.auto", "Game.slot12", ""}) {
        CAPTURE(name);
        CHECK_FALSE(importKind(name));
    }
}

TEST_CASE("Imported saves: the game's name in the file's") {
    CHECK(importStem("Dr. Mario.state1") == "Dr. Mario");
    CHECK(importStem("Game.gba.slot1.metadata") == "Game.gba");
    CHECK(importStem("Game.state.auto") == "Game");
    CHECK(importedName("Game.sav", "") == "Game.srm");
    CHECK(importedName("Game.gba.slot3", "") == "Game.state3");
    CHECK(importedName("Game.gba.state.metadata", "") == "Game.state.auto.metadata");
    // RetroArch's slot 0: the app has none.
    CHECK(importedName("Game.state", "") == "Game.state8");
    CHECK(importedName("game.state", "Game (USA).gba") == "Game (USA).state8");
    // And of a game with a dot in its name.
    CHECK(importedName("Dr. Mario.state", "") == "Dr. Mario.state8");
    CHECK(importedName("emerald.state2", "Pokemon - Emerald Version (USA, Europe).gba") == "Pokemon - Emerald Version (USA, Europe).state2");
}

TEST_CASE("Imported saves: the console") {
    CHECK(importSystem("GBA", "Game.srm") == "gba");
    CHECK(importSystem("PCSX-ReARMed", "Game.srm") == "psx");
    CHECK(importSystem("saves", "Game.gba.state") == "gba");
    CHECK_FALSE(importSystem("saves", "Game.srm"));
}

TEST_CASE("Imported saves: the game in the library") {
    const SaveMatcher matcher({
        {"Pokemon - Emerald Version (USA, Europe).gba", "Pokemon - Emerald Version", "gba"},
        {"Tetris (World).gb", "Tetris", "gb"},
        {"Tetris (USA).nes", "Tetris", "nes"},
        {"mslug3.zip", "Metal Slug 3", "fbneo"},
        {"Sonic Advance (USA).gba", "Sonic Advance", "gba"},
        {"Sonic Advance 2 (USA).gba", "Sonic Advance 2", "gba"},
    });
    const auto find = [&](const char* stem, std::optional<std::string> system = {}) {
        const auto* game = matcher.find(stem, system);
        return game != nullptr ? game->romFileName : std::string();
    };
    CHECK(find("pokemon - emerald version (usa, europe)") == "Pokemon - Emerald Version (USA, Europe).gba");
    CHECK(find("Pokemon Emerald") == "Pokemon - Emerald Version (USA, Europe).gba");
    CHECK(find("Tetris", "nes") == "Tetris (USA).nes");
    CHECK(find("Tetris", "snes") == "");
    CHECK(find("Metal Slug 3") == "mslug3.zip");
    CHECK(find("Sonic Advance") == "Sonic Advance (USA).gba");
    // Two could be it.
    CHECK(find("Sonic Adv", "gba") == "");
    CHECK(find("abc") == "");
}
