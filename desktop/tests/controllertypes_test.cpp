// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
// Which controller each port has: chosen, or by the game's file.
#include "doctest.h"

#include <filesystem>
#include <fstream>

#include "controllertypes.h"

using app::ControllerTypes;
using lemuroid::catalog::findSystemById;

namespace {

struct TemporaryFile {
    std::filesystem::path path;

    TemporaryFile(const std::string& name, const std::string& bytes) : path(std::filesystem::temp_directory_path() / ("neobandit-types-" + name)) {
        std::ofstream(path, std::ios::binary) << bytes;
    }
    ~TemporaryFile() { std::filesystem::remove(path); }
    std::string text() const { return path.string(); }
};

/** With what its header says about controllers. */
std::string megaDrive(const std::string& controllers) {
    std::string rom(0x400, ' ');
    rom.replace(0x100, 4, "SEGA");
    rom.replace(0x190, controllers.size(), controllers);
    return rom;
}

std::string first(const ControllerTypes& types) { return types.types().at(0)->touchControllerId; }

} // namespace

TEST_CASE("PlayStation: standard, unless the user chose") {
    const auto& psx = *findSystemById("PSX");
    CHECK(first({psx, "Game", "", {}}) == "PSX");
    ControllerTypes types(psx, "Game", "", {{ControllerTypes::keyOf(psx, 0), "dualshock"}});
    CHECK(first(types) == "PSX_DUALSHOCK");
    CHECK(types.types().at(1)->touchControllerId == "PSX");
    CHECK(types.choose(ControllerTypes::keyOf(psx, 1), "dualshock"));
    CHECK(types.types().at(1)->touchControllerId == "PSX_DUALSHOCK");
    CHECK_FALSE(types.choose("something else", "dualshock"));
}

TEST_CASE("Mega Drive: what the game's header says") {
    const auto& genesis = *findSystemById("GENESIS");
    const TemporaryFile three("3.md", megaDrive("J")), six("6.md", megaDrive("J6"));
    CHECK(first({genesis, "Game", three.text(), {}}) == "GENESIS_3");
    CHECK(first({genesis, "Game", six.text(), {}}) == "GENESIS_6");
    CHECK(first({genesis, "Game", six.text(), {{ControllerTypes::keyOf(genesis, 0), "default_3"}}}) == "GENESIS_3");
    // Can't be read: as on Android.
    CHECK(first({genesis, "Game", "nothing.md", {}}) == "GENESIS_6");
}

TEST_CASE("Mega CD: the header is in a track") {
    const auto& cd = *findSystemById("SEGACD");
    const TemporaryFile track("cd.bin", megaDrive("J")), cue("cd.cue", "FILE \"neobandit-types-cd.bin\" BINARY\n");
    CHECK(first({cd, "Game", cue.text(), {}}) == "GENESIS_3");
}

TEST_CASE("Arcade: once the core says it") {
    const auto& fbneo = *findSystemById("FBNEO");
    ControllerTypes types(fbneo, "Game", "", {});
    CHECK(first(types) == "ARCADE_4");
    types.setSixButtons(true);
    CHECK(first(types) == "ARCADE_6");
    ControllerTypes chosen(fbneo, "Game", "", {{ControllerTypes::keyOf(fbneo, 0), "default_4"}});
    chosen.setSixButtons(true);
    CHECK(first(chosen) == "ARCADE_4");
}

TEST_CASE("WonderSwan: how it's held") {
    const auto& swan = *findSystemById("WS");
    std::string rom(64, '\0');
    const TemporaryFile wide("wide.ws", rom);
    rom[64 - 10 + 6] = 1;
    const TemporaryFile tall("tall.ws", rom);
    CHECK(first({swan, "Game", wide.text(), {}}) == "WS_LANDSCAPE");
    CHECK(first({swan, "Game", tall.text(), {}}) == "WS_PORTRAIT");
    CHECK(first({swan, "Game", "nothing.ws", {}}) == "WS_LANDSCAPE");
}

TEST_CASE("Without a game") {
    ControllerTypes none;
    none.setSixButtons(true);
    CHECK(none.types().empty());
    CHECK_FALSE(none.choose("anything", "default"));
}
