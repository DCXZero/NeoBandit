// SPDX-License-Identifier: GPL-3.0-or-later
#include "doctest.h"

#include <filesystem>
#include <fstream>

#include "bios/bios.h"
#include "library/arcade.h"
#include "util/files.h"

using namespace lemuroid;
using namespace lemuroid::bios;

namespace {

/** A zip whose list says that it has files of these checksums. */
void writeZip(const std::string& path, const std::vector<uint32_t>& checksums) {
    std::string out;
    const auto put = [&](uint64_t value, int bytes) { for (int i = 0; i < bytes; i++) out += char(value >> (8 * i)); };
    for (const auto crc : checksums) {
        put(0x02014b50, 4), put(20, 2), put(20, 2), put(0, 2), put(0, 2), put(0, 4), put(crc, 4), put(0, 4), put(0, 4);
        put(1, 2), put(0, 2), put(0, 2), put(0, 2), put(0, 2), put(0, 4), put(0, 4);
        out += 'a';
    }
    const auto size = out.size();
    put(0x06054b50, 4), put(0, 2), put(0, 2), put(checksums.size(), 2), put(checksums.size(), 2), put(size, 4), put(0, 4), put(0, 2);
    std::filesystem::create_directories(files::pathOf(path).parent_path());
    std::ofstream(files::pathOf(path), std::ios::binary) << out;
}

std::string freshDirectory() {
    const auto path = std::filesystem::temp_directory_path() / "neobandit_arcade_test";
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
    return path.string();
}

} // namespace

TEST_CASE("arcade BIOS: which games need which") {
    const auto slug = arcade::find("fbneo", "mslug3.zip");
    REQUIRE(slug);
    CHECK(slug->bios->name == "neogeo");
    CHECK(slug->zips == std::vector<std::string> {"mslug3.zip", "neogeo.zip"});
    // A clone: its files may be in the parent's.
    CHECK(arcade::find("fbneo", "MSLUG3A.ZIP")->zips == std::vector<std::string> {"mslug3a.zip", "mslug3.zip", "neogeo.zip"});
    CHECK_FALSE(arcade::find("fbneo", "sf2.zip"));
    // One that needs no BIOS.
    const auto fighter = arcade::find("fbneo", "sf2ce.zip");
    CHECK((fighter ? fighter->bios : nullptr) == nullptr);
    CHECK(arcade::find("fbneo", "1941j.zip")->parent == "1941");
    CHECK(arcade::find("mame2003plus", "pacman.zip")->zips == std::vector<std::string> {"pacman.zip", "puckman.zip"});
    CHECK_FALSE(arcade::find("nes", "mslug3.zip"));
    CHECK(arcade::find("mame2003plus", "kov.zip")->bios->name == "pgm");
    for (const auto* sets : {&arcade::FBNEO, &arcade::MAME2003PLUS}) {
        for (const auto& bios : sets->bioses) CHECK_MESSAGE((!bios.checksums.empty() && !bios.games.empty()), bios.name);
    }
}

TEST_CASE("arcade BIOS: split, merged and non-merged sets") {
    const auto directory = freshDirectory();
    const auto at = [&](const std::string& name) { return files::join(directory, name); };
    const auto& neogeo = *arcade::find("fbneo", "mslug3.zip")->bios;
    // uni-bios_4_0.rom, and one of the game's own.
    writeZip(at("nonmerged.zip"), {0xb07edfd5, 0xa7aab458});
    writeZip(at("split.zip"), {0xb07edfd5});
    CHECK(arcade::has(at("nonmerged.zip"), neogeo));
    CHECK_FALSE(arcade::has(at("split.zip"), neogeo));
    CHECK_FALSE(arcade::has(at("nothing.zip"), neogeo));

    CHECK_FALSE(arcade::inSystemFolder("fbneo", directory, neogeo));
    writeZip(at("fbneo/neogeo.zip"), {0x9036d879});
    CHECK(arcade::inSystemFolder("fbneo", directory, neogeo));
    CHECK_FALSE(arcade::inSystemFolder("mame2003plus", directory, neogeo));
}

TEST_CASE("the BIOS files that games need") {
    const auto directory = freshDirectory();
    const auto needed = neededFiles({
        {"psx", "PCSX_REARMED", "Crash Bandicoot (USA)"},
        {"psx", "PCSX_REARMED", "Spyro the Dragon (USA)"},
        {"lynx", "HANDY", "California Games (USA, Europe)"},
        {"nes", "FCEUMM", "Contra (USA)"},
        {"gba", "MGBA", "Golden Sun (USA, Europe)"},
        {"fbneo", "FBNEO", "Metal Slug 3", "neogeo.zip"},
        {"fbneo", "FBNEO", "Street Fighter II"},
    }, directory);
    REQUIRE(needed.size() == 3);
    const auto is = [](const NeededFile& one, const std::string& file, Need need, int games) { return one.file == file && one.need == need && one.games == games; };
    // The required ones first.
    CHECK(((needed[0].file == "neogeo.zip" && needed[1].file == "lynxboot.img") || (needed[0].file == "lynxboot.img" && needed[1].file == "neogeo.zip")));
    CHECK(is(needed[2], "scph5501.bin", Need::Recommended, 2));

    // Any of the region's versions will do.
    std::ofstream(files::pathOf(files::join(directory, "scph1001.bin"))) << "x";
    CHECK(neededFiles({{"psx", "PCSX_REARMED", "Crash Bandicoot (USA)"}}, directory).empty());
    CHECK(neededFiles({{"psx", "PCSX_REARMED", "Vib-Ribbon (Japan)"}}, directory).size() == 1);
}
