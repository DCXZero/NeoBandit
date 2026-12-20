// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "input/controllers.h"
#include "input/remaps.h"
#include "input/turbo.h"

using namespace lemuroid;
using namespace lemuroid::input;

namespace {

std::vector<catalog::ControllerConfig> controllers(std::initializer_list<const char*> names) {
    std::vector<catalog::ControllerConfig> result;
    for (const char* name : names) result.push_back({.name = name, .displayName = "", .touchControllerId = ""});
    return result;
}

} // namespace

TEST_CASE("Controller types") {
    auto genesis = controllers({"default", "default_6"});
    auto swan = controllers({"default", "portrait"});
    auto plain = controllers({"default", "other"});

    CHECK(controllerPreferenceKey("md", "genesis_plus_gx", 0) == "pref_key_controller_type_md_genesis_plus_gx_0");
    CHECK(supportsAutomatic(0, genesis));
    CHECK_FALSE(supportsAutomatic(1, genesis));
    CHECK_FALSE(supportsAutomatic(0, plain));

    CHECK(chooseController(0, genesis, std::nullopt, true, std::nullopt) == 1);
    CHECK(chooseController(0, genesis, std::nullopt, false, std::nullopt) == 0);
    CHECK(chooseController(0, genesis, std::nullopt, std::nullopt, std::nullopt) == 0);
    CHECK(chooseController(0, genesis, std::string("automatic"), true, std::nullopt) == 1);
    CHECK(chooseController(0, genesis, std::string("default"), true, std::nullopt) == 0);
    CHECK(chooseController(0, genesis, std::string("gone"), true, std::nullopt) == 0);
    CHECK(chooseController(0, swan, std::nullopt, std::nullopt, true) == 1);
    CHECK(chooseController(0, swan, std::nullopt, std::nullopt, std::nullopt) == 0);
    CHECK(chooseController(0, plain, std::string("other"), std::nullopt, std::nullopt) == 1);
    CHECK(chooseController(0, plain, std::string("automatic"), true, std::nullopt) == 0);

    CHECK(usesAutomatic(genesis, std::nullopt));
    CHECK(usesAutomatic(genesis, std::string("automatic")));
    CHECK_FALSE(usesAutomatic(genesis, std::string("default")));
    CHECK_FALSE(usesAutomatic(plain, std::nullopt));
}

TEST_CASE("Automatic controller detection") {
    std::vector<uint8_t> cart(0x200, ' ');
    std::string sega = "SEGA";
    std::copy(sega.begin(), sega.end(), cart.begin() + 0x100);
    std::string io = "J6              ";
    std::copy(io.begin(), io.end(), cart.begin() + 0x190);
    CHECK(segaIoSupport(cart, "game.md") == io);

    std::vector<uint8_t> raw(0x210 + 0x190, ' ');
    std::string disc = "SEGADISCSYSTEM";
    std::copy(disc.begin(), disc.end(), raw.begin() + 0x10);
    std::copy(io.begin(), io.end(), raw.begin() + 0x10 + 0x190);
    CHECK(segaIoSupport(raw, "game.bin") == io);

    // .smd: interleaved.
    std::vector<uint8_t> smd(SEGA_HEAD_BYTES, 0);
    for (int i = 0; i < 16; i++) {
        int offset = 0x190 + i;
        int index = offset % 2 == 0 ? 8192 + offset / 2 : offset / 2;
        smd[512 + index] = static_cast<uint8_t>(io[i]);
    }
    CHECK(segaIoSupport(smd, "GAME.SMD") == io);
    CHECK_FALSE(segaIoSupport(std::vector<uint8_t>(100, 0), "game.smd"));
    CHECK_FALSE(segaIoSupport(std::vector<uint8_t>(0x300, 0), "game.md"));

    CHECK(segaSixButtons("Sonic", std::nullopt));
    CHECK(segaSixButtons("Sonic", std::string("J6")));
    CHECK_FALSE(segaSixButtons("Sonic", std::string("J")));
    CHECK(segaSixButtons("Sonic", std::string("")));
    CHECK(segaSixButtons("Comix Zone (USA) [!]", std::string("J")));
    CHECK(segaSixButtons("lost vikings, the (Europe)", std::string("J")));

    CHECK_FALSE(arcadeSixButtons({}));
    CHECK(arcadeSixButtons({0, 1, 8, 9, 10}) == true);
    CHECK(arcadeSixButtons({0, 1, 8, 2, 3}) == false);

    std::vector<uint8_t> footer(10, 0);
    CHECK(wonderSwanVertical(footer) == false);
    footer[6] = 1;
    CHECK(wonderSwanVertical(footer) == true);
    CHECK_FALSE(wonderSwanVertical({1, 2}));
}

TEST_CASE("Button remaps") {
    auto remaps = parseRemaps(
            "input_player1_btn_a = \"9\"\n"
            "  input_player1_btn_b = -1\r\n"
            "input_player2_btn_x=\"8\"\n"
            "input_player1_btn_y = \"1\"\n"     // to itself: skipped
            "input_player1_btn_start = \"16\"\n" // not a RetroPad button
            "input_player0_btn_a = \"0\"\n"     // no player 0
            "input_player1_btn_foo = \"0\"\n"
            "# input_player1_btn_l = \"11\"\n"
            "input_player1_analog_dpad_mode = \"1\"\n");
    CHECK(remaps.size() == 2);
    CHECK(remaps[0] == std::map<int, int>{{8, 9}, {0, NO_BUTTON}});
    CHECK(remaps[1] == std::map<int, int>{{9, 8}});
    CHECK(parseRemaps("").empty());

    CHECK(remapFolders("FBNEO") == std::vector<std::string>{"FinalBurn Neo", "FBNeo"});
    CHECK(remapFolders("PPSSPP") == std::vector<std::string>{"PPSSPP"});
}

TEST_CASE("Turbo") {
    Turbo turbo;
    CHECK(turbo.beginRestore());
    CHECK_FALSE(turbo.beginRestore());

    // A button without turbo goes to the core.
    CHECK(turbo.onButton(0, 8, true) == Turbo::Action::Pass);
    CHECK(turbo.onButton(0, 8, false) == Turbo::Action::Pass);

    // Turbo held: toggles A.
    turbo.setTurboHeld(0, true);
    CHECK(turbo.onButton(0, 8, true) == Turbo::Action::Consumed);
    CHECK(turbo.onButton(0, 8, false) == Turbo::Action::Consumed);
    CHECK(turbo.takeChanged());
    CHECK_FALSE(turbo.takeChanged());
    // Start can't have turbo.
    CHECK(turbo.onButton(0, 3, true) == Turbo::Action::Pass);
    turbo.setTurboHeld(0, false);
    CHECK(turbo.buttons(0) == std::set<int>{8});
    CHECK(turbo.encode() == "0:8");

    CHECK(turbo.onButton(0, 8, true) == Turbo::Action::StartRepeat);
    CHECK(turbo.onButton(1, 8, true) == Turbo::Action::Pass);
    CHECK(turbo.releaseAll() == std::vector<Turbo::PortButton>{{0, 8}});
    CHECK(turbo.onButton(0, 8, false) == Turbo::Action::Pass);

    CHECK(turbo.onButton(0, 8, true) == Turbo::Action::StartRepeat);
    CHECK(turbo.onButton(0, 8, false) == Turbo::Action::StopRepeat);

    // Restore applies only if nothing was toggled.
    turbo.restore({{1, {0}}});
    CHECK(turbo.buttons(1).empty());

    CHECK(turbo.onButton(0, 8, true) == Turbo::Action::StartRepeat);
    CHECK(turbo.clear(false).size() == 1);
    CHECK_FALSE(turbo.takeChanged());
    CHECK(turbo.buttons(0).empty());
    CHECK(turbo.beginRestore());
    turbo.restore({{1, {0}}});
    CHECK(turbo.buttons(1) == std::set<int>{0});
    turbo.clear(true);
    CHECK(turbo.takeChanged());
    CHECK_FALSE(turbo.beginRestore());

    CHECK(Turbo::encode({{0, {9, 8}}, {1, {}}, {2, {0}}}) == "0:8,9;2:0");
    CHECK(Turbo::decode("0:8,9,3,x;2:0;bad;3") == std::map<int, std::set<int>>{{0, {8, 9}}, {2, {0}}, {3, {}}});
    CHECK(Turbo::decode("").empty());
}

#include "input/keypad.h"

TEST_CASE("Keypads") {
    CHECK(keypadFor("FCEUMM").empty());
    auto coleco = keypadFor("GEARCOLECO");
    REQUIRE(coleco.size() == 12);
    CHECK(coleco[0].label == "1");
    CHECK(coleco[0].kind == KeypadKey::Kind::Button);
    CHECK(coleco[0].code == 1);
    CHECK(coleco[8].kind == KeypadKey::Kind::Stick);
    CHECK(keypadFor("FREEINTV")[9].code == '[');
    auto a5200 = keypadFor("A5200");
    REQUIRE(a5200.size() == 12);

    KeypadSticks sticks;
    CHECK(sticks.onKey(a5200, 1, true) == std::pair<float, float>{0, -1});
    CHECK(sticks.onKey(a5200, 3, true) == std::pair<float, float>{-1, 0});
    // Letting the last go goes back to the one still held.
    CHECK(sticks.onKey(a5200, 3, false) == std::pair<float, float>{0, -1});
    CHECK(sticks.onKey(a5200, 1, false) == std::pair<float, float>{0, 0});
    // Another stick doesn't mix in.
    CHECK(sticks.onKey(coleco, 8, true) == std::pair<float, float>{0, 1});
    CHECK(sticks.onKey(a5200, 5, true) == std::pair<float, float>{1, 0});
    CHECK(sticks.onKey(coleco, 8, false) == std::pair<float, float>{0, 0});
}
