// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "bios/bios.h"
#include "util/files.h"

#include <filesystem>
#include <fstream>
#include <set>

using namespace lemuroid;

namespace {

std::string tempDirectory() {
    auto path = std::filesystem::temp_directory_path() / "lemuroid_bios_test";
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
    return path.string();
}

void writeFile(const std::string& path, const std::string& content) {
    std::ofstream(path, std::ios::binary) << content;
}

}

TEST_CASE("CRC32 matches zip's") {
    std::string text = "123456789";
    CHECK(files::crc32(0, reinterpret_cast<const uint8_t*>(text.data()), text.size()) == 0xCBF43926u);
    CHECK(files::crcToHex(0x0D973C9Du) == "0d973c9d");
}

TEST_CASE("BIOS found by CRC, then by name and size") {
    auto byCrc = bios::find("whatever.bin", 1, std::string("8D8CB7E4"));
    // However its letters are written.
    CHECK(bios::find("whatever.bin", 1, std::string("8d8cb7e4")).has_value());
    // An arcade set goes by its own name, not by the only file in it.
    CHECK(bios::isKnownBiosName("cchip.zip", 3000));
    CHECK_FALSE(bios::isKnownBiosName("cchip_upd78c11.bin", 4096));
    REQUIRE(byCrc);
    CHECK(byCrc->byCrc);
    CHECK(bios::supportedBios()[byCrc->index].libretroFileName == "scph5501.bin");

    auto byName = bios::find("SCPH5501.BIN", 512 * 1024, std::nullopt);
    REQUIRE(byName);
    CHECK_FALSE(byName->byCrc);

    CHECK_FALSE(bios::find("scph5501.bin", 1000, std::nullopt));
    CHECK(bios::isKnownBiosName("nds7.bin", 16 * 1024));
    CHECK(bios::isKnownBiosName("NeoGeo.zip", 123456));
    CHECK_FALSE(bios::isKnownBiosName("mario.nes", 40976));
    CHECK(bios::isKnownBiosName("skns.zip", 931499));
    // The Neo Geo CD core makes these itself.
    CHECK_FALSE(bios::isKnownBiosName("ng-lo.rom", 64 * 1024));
}

TEST_CASE("BIOS: no two entries are the same file") {
    std::set<std::string> paths, checksums;
    for (const auto& one : bios::supportedBios()) {
        CHECK_MESSAGE(paths.insert(one.libretroFileName).second, one.libretroFileName);
        if (one.externalCRC32) CHECK_MESSAGE(checksums.insert(*one.externalCRC32).second, one.libretroFileName);
        CHECK_MESSAGE(catalog::findSystemById(one.systemId) != nullptr, one.systemId);
    }
}

TEST_CASE("BIOS lists: one of each group, found when any of it is there") {
    std::string directory = tempDirectory();
    const auto found = [&](const std::string& file) -> std::optional<bool> {
        for (const auto& one : bios::listed(directory)) {
            if (bios::supportedBios()[one.index].libretroFileName == file) return one.found;
        }
        return std::nullopt;
    };
    CHECK(bios::listed(directory).size() == 34);
    CHECK(found("scph5501.bin") == false);
    CHECK(found("neocd/uni-bioscd.rom") == false);
    CHECK_FALSE(found("scph1001.bin"));

    writeFile(files::join(directory, "scph1001.bin"), "x");
    CHECK(bios::listed(directory).size() == 34);
    CHECK(bios::listed(directory).back().found);
    CHECK_FALSE(bios::listed(directory).front().found);
    CHECK(found("scph5501.bin") == true);
    CHECK(found("scph5500.bin") == false);
    CHECK_FALSE(found("scph1001.bin"));
}

TEST_CASE("missing BIOS follow the game's region") {
    const auto* segaCd = catalog::findSystemById("SEGACD");
    REQUIRE(segaCd);
    const auto& core = segaCd->cores.front();
    std::string directory = tempDirectory();

    auto missing = bios::missingBiosFiles(core, "Sonic CD (Europe)", directory);
    REQUIRE(missing.size() == 1);
    CHECK(missing[0] == "bios_CD_E.bin");

    CHECK(bios::missingBiosFiles(core, "Sonic CD", directory).size() == 3);

    writeFile(files::join(directory, "bios_CD_E.bin"), "x");
    CHECK(bios::missingBiosFiles(core, "Sonic CD (Europe)", directory).empty());
}

TEST_CASE("import keeps a present copy and replaces an unverified one") {
    std::string directory = tempDirectory();
    auto byName = bios::find("lynxboot.img", 512, std::nullopt);
    REQUIRE(byName);
    std::string path = files::join(directory, "lynxboot.img");

    CHECK(bios::planImport(directory, *byName, 5000).value() == path);

    writeFile(path, "not the real bios");
    CHECK_FALSE(bios::planImport(directory, *byName, 7300).has_value());
    CHECK(files::modifiedTimeMs(path) == 7000);

    auto byCrc = bios::find("lynxboot.img", 512, std::string("0D973C9D"));
    REQUIRE(byCrc);
    CHECK(bios::planImport(directory, *byCrc, 9000).value() == path);

    bios::deleteBiosBefore(directory, 8000);
    CHECK_FALSE(files::exists(path));
}

TEST_CASE("tidy: one copy of each BIOS, where its core looks") {
    namespace fs = std::filesystem;
    const std::string directory = tempDirectory();
    const auto at = [&](const std::string& name) { return files::join(directory, name); };
    const auto put = [&](const std::string& name, const std::string& contents) {
        fs::create_directories(files::pathOf(at(name)).parent_path());
        writeFile(at(name), contents);
    };
    const std::string boot(512, 'l'), logo(256, 'g'), otherLogo(256, 'h');
    put("Mine/Arcade/pgm.zip", "pgm");
    put("Mine/Arcade/neogeo.zip", "neogeo");
    put("fbneo/neogeo.zip", "neogeo");
    put("Mine/lynxboot.img", boot);
    put("lynxboot.img", boot);
    put("Mine/gb_bios.bin", otherLogo);
    put("gb_bios.bin", logo);
    put("Copy/skns.zip", "skns");
    put("Mine/skns.zip", "skns");
    put("Mupen64plus/mupen64plus.ini", "settings");
    put("Mine/notes.txt", "mine");
    fs::create_directories(files::pathOf(at("Empty/Inside")));

    const auto tidied = bios::tidy(directory);
    CHECK(tidied.moved == std::vector<std::string> {"skns.zip", "pgm.zip"});
    CHECK(std::set<std::string>(tidied.removed.begin(), tidied.removed.end()) == std::set<std::string> {"neogeo.zip", "lynxboot.img", "skns.zip"});
    for (const char* name : {"fbneo/pgm.zip", "fbneo/neogeo.zip", "fbneo/skns.zip", "lynxboot.img", "gb_bios.bin", "Mupen64plus/mupen64plus.ini", "Mine/notes.txt"}) {
        CHECK_MESSAGE(files::exists(at(name)), name);
    }
    // Another version: it isn't a copy.
    CHECK(files::exists(at("Mine/gb_bios.bin")));
    for (const char* name : {"Mine/Arcade", "Mine/lynxboot.img", "Copy", "Empty"}) CHECK_MESSAGE(!files::exists(at(name)), name);

    const auto again = bios::tidy(directory);
    CHECK(again.moved.empty());
    CHECK(again.removed.empty());
    CHECK(bios::tidy(at("nowhere")).moved.empty());
}

TEST_CASE("tidy: links stay, and so does the file they lead to") {
    namespace fs = std::filesystem;
    const std::string directory = tempDirectory();
    fs::create_directories(files::pathOf(files::join(directory, "Mine")));
    const auto file = files::join(directory, "Mine/lynxboot.img"), link = files::join(directory, "lynxboot.img");
    writeFile(file, std::string(512, 'l'));
    std::error_code error;
    fs::create_symlink(files::pathOf(file), files::pathOf(link), error);
    // Windows may not let us make one.
    if (error) return;
    const auto tidied = bios::tidy(directory);
    CHECK(tidied.moved.empty());
    CHECK(tidied.removed.empty());
    CHECK(files::exists(file));
    CHECK(files::exists(link));
}
