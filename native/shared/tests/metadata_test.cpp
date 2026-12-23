// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "library/metadata.h"

using namespace lemuroid::metadata;

namespace {

Rom rom(const std::string& system, const std::string& name, std::optional<std::string> title = std::nullopt) {
    return Rom{.name = name, .system = system, .romName = name + ".zip", .developer = "Dev", .title = title, .score = 80};
}

}

TEST_CASE("CRC match wins and builds the cover URL") {
    File file{.name = "Mario.nes", .size = 40000, .crc = "ABCD1234", .path = "/roms/nes/Mario.nes"};
    Candidates candidates{.byCrc = rom("nes", "Super Mario Bros. (World)"), .byFileName = rom("snes", "Other")};
    auto metadata = identify(file, candidates);
    REQUIRE(metadata);
    CHECK(metadata->system == "nes");
    CHECK(metadata->name == "Super Mario Bros. (World)");
    CHECK(metadata->score == 80);
    CHECK(metadata->thumbnail ==
          "https://thumbnails.libretro.com/Nintendo - Nintendo Entertainment System/Named_Boxarts/Super Mario Bros. (World).png");
}

TEST_CASE("CRC \"0\" is ignored") {
    File file{.name = "x.nes", .crc = "0"};
    Candidates candidates{.byCrc = rom("snes", "Wrong")};
    auto metadata = identify(file, candidates);
    REQUIRE(metadata);
    CHECK(metadata->system == "nes"); // unique extension
    CHECK(metadata->name == "x");
    CHECK(!metadata->thumbnail);
}

TEST_CASE("Cover names replace forbidden characters; MAME 2003-Plus uses MAME's covers") {
    CHECK(coverUrl("mame2003plus", "A/B: C?") == "https://thumbnails.libretro.com/MAME/Named_Boxarts/A_B_ C_.png");
}

TEST_CASE("Arcade: FBNeo preferred, title shown, BIOS skipped") {
    File file{.name = "sf2.zip", .path = "primary:ROMS/Arcade/sf2.zip"};
    CHECK(needsArcadeLookup(file));
    Candidates candidates{.arcade = {rom("mame2003plus", "Street Fighter II"), rom("fbneo", "Street Fighter II (World)", "Street Fighter II")}};
    auto metadata = identify(file, candidates);
    REQUIRE(metadata);
    CHECK(metadata->system == "fbneo");
    CHECK(metadata->name == "Street Fighter II");
    CHECK(metadata->thumbnail == "https://thumbnails.libretro.com/FBNeo - Arcade Games/Named_Boxarts/Street Fighter II (World).png");

    CHECK(isArcadeBios(File{.name = "NeoGeo.ZIP", .path = "/roms/fbneo/NeoGeo.ZIP"}));
    CHECK(!identify(File{.name = "neogeo.zip", .path = "/roms/fbneo/neogeo.zip"}, candidates));
    CHECK(!isArcadeBios(File{.name = "neogeo.zip", .path = "/roms/other/neogeo.zip"}));
    CHECK(!needsArcadeLookup(File{.name = "sf2.zip", .path = "/roms/fbneo2/sf2.zip"}));
}

TEST_CASE("Start-up files of add-ons aren't games") {
    CHECK(!identify(File{.name = "fdsbios.nes", .path = "/roms/nes/fdsbios.nes"}, {}));
    CHECK(!identify(File{.name = "IPL.n64", .path = "/roms/n64/IPL.n64"}, {}));
    CHECK(identify(File{.name = "Iplay.n64", .path = "/roms/n64/Iplay.n64"}, {}));
}

TEST_CASE("Path and supported extension: longest system name first, ES-DE folders") {
    auto gba = identify(File{.name = "game.gba", .path = "/roms/gba/game.gba"}, {});
    REQUIRE(gba);
    CHECK(gba->system == "gba");
    // "bin" is shared: the folder decides (ES-DE's "pcengine" for "pce").
    auto pce = identify(File{.name = "game.bin", .path = "/ROMS/PCEngine/game.bin"}, {});
    REQUIRE(pce);
    CHECK(pce->system == "pce");
    CHECK(!identify(File{.name = "game.bin", .path = "/roms/misc/game.bin"}, {}));
}

TEST_CASE("Known system from the serial scanner") {
    auto psx = identify(File{.name = "game.cue", .systemDbName = "psx"}, {});
    REQUIRE(psx);
    CHECK(psx->system == "psx");
    CHECK(psx->romName == "game.cue");
}

TEST_CASE("PS1 entries over 1 GB in single-disc images are PS2 games") {
    Candidates candidates{.bySerial = rom("psx", "Game")};
    CHECK(!identify(File{.name = "g.iso", .size = 2'000'000'000LL, .serial = "SLUS-20000"}, candidates));
    CHECK(identify(File{.name = "g.pbp", .size = 2'000'000'000LL, .serial = "SLUS-00001"}, candidates));
    CHECK(identify(File{.name = "g.iso", .size = 700'000'000LL, .serial = "SLUS-00001"}, candidates));
}

TEST_CASE("Unknown database system skips the file") {
    CHECK(!identify(File{.name = "x.nes", .crc = "1"}, Candidates{.byCrc = rom("unknown", "X")}));
}

TEST_CASE("A file with the original's name isn't the hack or translation made from it") {
    const auto named = [](const std::string& name, const std::string& file) {
        auto metadata = identify(File{.name = file}, {.byFileName = Rom{.name = name, .system = "gba", .romName = file, .developer = "Dev"}});
        REQUIRE(metadata);
        CHECK(metadata->system == "gba");
        return *metadata->name;
    };
    CHECK(named("Pokemon Glazed [Hack by Redriders180]", "Pokemon - Emerald Version (USA, Europe).gba") == "Pokemon - Emerald Version (USA, Europe)");
    CHECK(named("Noobow (Japan) [T-En by Somebody]", "Noobow (Japan).gba") == "Noobow (Japan)");
    CHECK(named("Crystal Clear [Hack by ShockSlayer]", "Crystal_Clear.gba") == "Crystal Clear [Hack by ShockSlayer]");
    CHECK(named("Noobow (Japan) [T-En by Somebody]", "Noobow (Japan) [T-En].gba") == "Noobow (Japan) [T-En by Somebody]");
    CHECK(named("Jimmy (World)", "Jimmy (World) (Unl).gba") == "Jimmy (World)");
    // Its contents say that it's the hack, whatever its name.
    const Rom glazed{.name = "Pokemon Glazed [Hack by Redriders180]", .system = "gba"};
    CHECK(identify(File{.name = "Pokemon - Emerald Version (USA, Europe).gba", .crc = "B56D1A8A"}, {.byCrc = glazed, .byFileName = glazed})->name == glazed.name);
}
