// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "saves/coresaves.h"
#include "saves/saves.h"
#include "saves/statefiles.h"
#include "util/jsonreader.h"

#include <random>
#include <zlib.h>

using namespace lemuroid;

TEST_CASE("Save and state names") {
    CHECK(saves::saveRamName("Game (USA).sfc") == "Game (USA).srm");
    CHECK(saves::savName("Game.gba") == "Game.sav");
    CHECK(saves::autoSaveName("Game.gba") == "Game.state.auto");
    CHECK(saves::slotName("Game.gba", 0) == "Game.state1");
    CHECK(saves::backupName("Game.state.auto", 2) == "Game.state.auto.bak2");
    CHECK(saves::previewSlotName("Game.gba", 0) == "Game.state.auto");
    CHECK(saves::previewSlotName("Game.gba", 3) == "Game.state3");
    CHECK(saves::allStateNames("G.nes").size() == 1 + 2 + 8);
    CHECK(saves::stateStem("Game.v2.state2.metadata") == "Game.v2");
    CHECK(saves::stateStem("Game.state.auto") == "Game");
    CHECK(!saves::stateStem("Game.state.auto.bak1"));
    CHECK(!saves::stateStem("Game.srm"));
}

TEST_CASE("State backup plan") {
    using Kind = saves::Operation::Kind;
    std::set<std::string> existing = {"G.state.auto", "G.state.auto.metadata", "G.state.auto.bak1", "G.state.auto.bak2"};
    auto plan = saves::stateBackupPlan("G.state.auto", 2, existing);
    REQUIRE(plan.size() == 4);
    CHECK((plan[0].kind == Kind::Delete && plan[0].from == "G.state.auto.bak2"));
    CHECK((plan[1].kind == Kind::Move && plan[1].from == "G.state.auto.bak1" && plan[1].to == "G.state.auto.bak2"));
    CHECK((plan[2].from == "G.state.auto" && plan[2].to == "G.state.auto.bak1"));
    CHECK((plan[3].from == "G.state.auto.metadata" && plan[3].to == "G.state.auto.bak1.metadata"));

    auto one = saves::stateBackupPlan("G.state.auto", 1, existing);
    REQUIRE(one.size() == 4);
    CHECK(one[0].from == "G.state.auto.bak1");
    CHECK(one[1].from == "G.state.auto.bak2");
    CHECK(saves::stateBackupPlan("G.state.auto", 0, existing).empty());
    CHECK(saves::backupsToKeep(5 * 1024 * 1024) == 2);
    CHECK(saves::backupsToKeep(20 * 1024 * 1024) == 1);
    CHECK(saves::backupsToKeep(20 * 1024 * 1024 + 1) == 0);
}

TEST_CASE("Battery save backups") {
    auto plan = saves::saveBackupPlan("G.srm", {"G.srm", "G.srm.bak1", "G.srm.bak2"});
    REQUIRE(plan.size() == 2);
    CHECK(plan[0].from == "G.srm.bak2");
    CHECK((plan[1].from == "G.srm.bak1" && plan[1].to == "G.srm.bak2"));

    uint8_t blank[4] = {0xFF, 0xFF, 0xFF, 0xFF};
    uint8_t progress[4] = {1, 2, 3, 4};
    CHECK(saves::isBlank(blank, 4));
    CHECK(saves::isBlank(blank, 0));
    CHECK(saves::shouldKeepSaveBackup(progress, 4, blank, 4, false));
    CHECK(!saves::shouldKeepSaveBackup(progress, 4, progress, 4, false));
    CHECK(saves::shouldKeepSaveBackup(progress, 4, progress, 4, true));
    CHECK(!saves::shouldKeepSaveBackup(blank, 4, progress, 4, true));
}

TEST_CASE("Which copy wins, autosave start guard") {
    CHECK(saves::fallbackWins(std::nullopt, 0));
    CHECK(saves::fallbackWins(20'000, 10'000));
    CHECK(!saves::fallbackWins(20'001, 10'000));
    CHECK(saves::isCurrent(0, 10'000));
    CHECK(!saves::isCurrent(0, 10'001));
    CHECK(!saves::backupToUse(1));
    CHECK(saves::backupToUse(2) == 1);
    CHECK(saves::backupToUse(3) == 2);
    CHECK(saves::backupToUse(4) == 0);
}

TEST_CASE("State metadata JSON as kotlinx.serialization writes it") {
    CHECK(saves::encodeMetadata({}) == "{}");
    CHECK(saves::encodeMetadata({.diskIndex = 1, .version = 2, .coreName = "fbneo"}) ==
          R"({"diskIndex":1,"version":2,"coreName":"fbneo"})");
    auto read = saves::decodeMetadata(R"({"coreName":"pcsx_rearmed","diskIndex":2})");
    CHECK(read.diskIndex == 2);
    CHECK(read.version == 0);
    CHECK(read.coreName == "pcsx_rearmed");
    CHECK(saves::decodeMetadata(R"({"diskIndex":1,"other":1})").diskIndex == 0);
    CHECK(saves::decodeMetadata("not json").diskIndex == 0);
    CHECK(saves::decodeMetadata(R"({"diskIndex":1.5})").diskIndex == 0);
}

TEST_CASE("The game's own save or the autosave") {
    const std::vector<uint8_t> played {1, 2, 3}, copied {1, 2, 4};
    const auto crc = saves::saveCrc(played.data(), played.size());
    CHECK(crc.size() == 8);
    const auto text = saves::encodeMetadata({.version = 1, .saveCrc = crc});
    CHECK(saves::decodeMetadata(text).saveCrc == crc);
    CHECK(saves::decodeMetadata(text).version == 1);
    // Another save counts even with an old date; the same one doesn't, even with a new date.
    CHECK(saves::saveReplacesAutoSave(crc, copied.data(), copied.size(), 1'000, 900'000));
    CHECK(!saves::saveReplacesAutoSave(crc, played.data(), played.size(), 900'000, 1'000));
    CHECK(!saves::saveReplacesAutoSave(crc, nullptr, 0, 900'000, 1'000));
    // Not known: by date.
    CHECK(!saves::saveReplacesAutoSave({}, copied.data(), copied.size(), 30'000, 1'000));
    CHECK(saves::saveReplacesAutoSave({}, copied.data(), copied.size(), 40'000, 1'000));
}

TEST_CASE("JSON reader") {
    auto value = json::parse(R"( {"a":[1,-2.5e3,true,null],"b":"x\u00e9\ud83d\ude00\n"} )");
    REQUIRE(value);
    CHECK(value->member("a")->items.size() == 4);
    CHECK(value->member("a")->items[0].asInt() == 1);
    CHECK(!value->member("a")->items[1].asInt());
    CHECK(value->member("b")->text == "x\xC3\xA9\xF0\x9F\x98\x80\n");
    CHECK(!json::parse("{\"a\":1,}"));
    CHECK(!json::parse("[1] x"));
    CHECK(!json::parse("01"));
}

TEST_CASE("rzip round trip (as RetroArchStatesTest)") {
    std::vector<uint8_t> state(300'000);
    std::mt19937 random(1);
    for (size_t i = 0; i < state.size(); i++) state[i] = i % 7 == 0 ? static_cast<uint8_t>(random()) : 0;
    auto encoded = statefiles::encodeRzip(state.data(), state.size());
    CHECK(std::string(encoded.begin(), encoded.begin() + 8) == std::string("#RZIPv\x01#"));
    CHECK(encoded.size() < state.size());
    CHECK(statefiles::decode(encoded.data(), encoded.size()) == state);

    auto empty = statefiles::encodeRzip(nullptr, 0);
    CHECK(statefiles::decode(empty.data(), empty.size()) == std::vector<uint8_t>());
    uint8_t raw[3] = {1, 2, 3};
    CHECK(statefiles::decode(raw, 3) == std::vector<uint8_t>{1, 2, 3});

    encoded[encoded.size() / 2] ^= 0xFF;
    CHECK(!statefiles::decode(encoded.data(), encoded.size()));
    CHECK(!statefiles::isSoundState(encoded.data(), encoded.size()));
}

TEST_CASE("gzip and RASTATE") {
    std::vector<uint8_t> inner = {'R', 'A', 'S', 'T', 'A', 'T', 'E', 1,
                                  'M', 'E', 'M', ' ', 3, 0, 0, 0, 7, 8, 9, 0, 0, 0, 0, 0,
                                  'E', 'N', 'D', ' ', 0, 0, 0, 0};
    // gzip it
    z_stream stream{};
    deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY);
    std::vector<uint8_t> gz(256);
    stream.next_in = inner.data();
    stream.avail_in = static_cast<uInt>(inner.size());
    stream.next_out = gz.data();
    stream.avail_out = static_cast<uInt>(gz.size());
    deflate(&stream, Z_FINISH);
    gz.resize(gz.size() - stream.avail_out);
    deflateEnd(&stream);
    CHECK(statefiles::decode(gz.data(), gz.size()) == std::vector<uint8_t>{7, 8, 9});
}

TEST_CASE("Core saves (as CoreSavesBackupTest)") {
    std::string id = "0123456789abcdef0123456789abcdef";
    for (const auto& path : {
             std::string("PSP/SAVEDATA/ULUS10041DATA00/DATA.BIN"),
             "Azahar/sdmc/Nintendo 3DS/" + id + "/" + id + "/title/00040000/00055d00/data/00000001/main",
             "Azahar/sdmc/Nintendo 3DS/" + id + "/" + id + "/extdata/00000000/0000055d/00000000/00000001",
             std::string("fbneo/sf2.hi"), std::string("fbneo/sf2.nv"), std::string("DOSBox-pure/Game.pure.zip"),
             std::string("Game.A1.bin")}) {
        CHECK_MESSAGE(coresaves::isCoreSave(path, 1000), path);
    }
    for (const auto& path : {
             std::string("Game.srm"), std::string("Game.srm.bak1"), std::string("PSP/SYSTEM/ppsspp.ini"),
             std::string("PSP/GAME/HOMEBREW/EBOOT.PBP"), std::string("PSP/SAVEDATA/X/DATA.BIN.tmp"),
             std::string("fbneo/sf2.hi.bak1"),
             "Azahar/sdmc/Nintendo 3DS/" + id + "/" + id + "/title/00040000/00055d00/content/00000000.app",
             "Azahar/nand/data/" + id + "/sysdata/00010011/00000000",
             std::string("Azahar/shaders/opengl/transferable/00040000.bin"), std::string("mame2003-plus/cache/x.bin")}) {
        CHECK_MESSAGE(!coresaves::isCoreSave(path, 1000), path);
    }
    CHECK(!coresaves::isCoreSave("DOSBox-pure/Game.pure.zip", coresaves::MAX_FILE_BYTES + 1));
    CHECK(coresaves::inScope("PSP/SAVEDATA/x", std::string("psp")));
    CHECK(!coresaves::inScope("psp", std::string("psp")));
    CHECK(!coresaves::inScope("PSP/SAVEDATA/x", std::nullopt));
    CHECK(coresaves::inScope("Game.A1.bin", std::nullopt));
    CHECK(coresaves::isFileOrBackup("sf2.hi.bak2", "sf2.hi"));
    CHECK(!coresaves::isFileOrBackup("sf2.hi.bakx", "sf2.hi"));
    CHECK(coresaves::stamp(12, 34) == "12,34");
}

TEST_CASE("Shader caches") {
    auto azahar = lemuroid::saves::shaderCache("CITRA");
    REQUIRE(azahar);
    CHECK(azahar->option == "citra_use_disk_shader_cache");
    CHECK(azahar->folder == "Azahar/shaders");
    CHECK_FALSE(lemuroid::saves::shaderCache("PPSSPP"));
}
