// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
// The keyboard and a made-up gamepad through Controls, with the engine's functions replaced by ones
// that write down what the game would get.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <SDL3/SDL.h>

#include <cstdarg>
#include <map>
#include <set>

#include "bindings.h"
#include "controls.h"
#include "input.h"
#include "keys.h"
#include "libretro.h"
#include "libretrodroid.h"
#include "platform.h"
#include "platform_sdl.h"

namespace {

std::map<unsigned, std::set<int>> held;
std::map<std::pair<unsigned, unsigned>, std::pair<float, float>> sticks;

} // namespace

namespace libretrodroid {
void LibretroDroid::onButton(unsigned port, int button, bool pressed) {
    if (pressed) held[port].insert(button);
    else held[port].erase(button);
}
void LibretroDroid::onMotionEvent(unsigned port, unsigned source, float x, float y) { sticks[{port, source}] = {x, y}; }
void LibretroDroid::onTouchEvent(float, float) {}
void LibretroDroid::onKeyboardEvent(bool, unsigned, unsigned) {}
void platform::log(platform::LogLevel, const char*, const char*, va_list) {}
} // namespace libretrodroid

namespace app {
void logLine(const std::string&) {}
std::string writtenOn(SDL_Scancode) { return {}; }
} // namespace app

using namespace app;
using Set = std::set<int>;

namespace {

SDL_Event key(SDL_Scancode place, bool down) {
    SDL_Event event {};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.scancode = place;
    event.key.down = down;
    return event;
}

struct Fixture {
    Controls controls;
    Fixture() {
        held.clear();
        sticks.clear();
        controls.setGame(lemuroid::catalog::findSystemById("SNES"), nullptr);
    }
    void press(SDL_Scancode place, bool down = true) {
        controls.handle(key(place, down));
        controls.send();
    }
};

/** A gamepad SDL takes for a real one. */
struct Pad {
    const bool first;
    SDL_JoystickID id = 0;
    SDL_Joystick* joystick = nullptr;
    explicit Pad(bool first = true) : first(first) {
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        if (first) REQUIRE(SDL_Init(SDL_INIT_GAMEPAD));
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.vendor_id = 0x1234;
        desc.product_id = 0x5678;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.name = "Test pad";
        id = SDL_AttachVirtualJoystick(&desc);
        REQUIRE(id != 0);
        joystick = SDL_OpenJoystick(id);
    }
    ~Pad() {
        SDL_CloseJoystick(joystick);
        SDL_DetachVirtualJoystick(id);
        if (first) SDL_Quit();
    }
    void button(int button, bool down) const { SDL_SetJoystickVirtualButton(joystick, button, down); }
    /** Triggers go from -1 to 1 before SDL makes them 0 to 1. */
    void trigger(int which, float value) const { axis(which, value * 2 - 1); }
    void axis(int axis, float value) const { SDL_SetJoystickVirtualAxis(joystick, axis, Sint16(value * 32767)); }
};

template<typename Take> void eachEvent(Take take) {
    SDL_UpdateJoysticks();
    SDL_Event event;
    while (SDL_PollEvent(&event)) take(event);
}

} // namespace

TEST_CASE("gamepads: how one is held now") {
    Pad pad;
    Controls controls;
    eachEvent([&](const SDL_Event& event) { controls.handle(event); });
    REQUIRE(controls.gamepads().size() == 1);
    const auto id = controls.gamepads().front().id;
    pad.trigger(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0);
    pad.trigger(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0.5f);
    pad.axis(SDL_GAMEPAD_AXIS_LEFTX, -1);
    pad.button(SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);
    eachEvent([](const SDL_Event&) {});
    const auto state = controls.stateOf(id);
    CHECK(state.down(SDL_GAMEPAD_BUTTON_DPAD_LEFT));
    CHECK_FALSE(state.down(SDL_GAMEPAD_BUTTON_SOUTH));
    CHECK(state.axes[SDL_GAMEPAD_AXIS_LEFTX] == doctest::Approx(-1).epsilon(0.01));
    CHECK(state.axes[SDL_GAMEPAD_AXIS_LEFT_TRIGGER] == doctest::Approx(0).epsilon(0.01));
    CHECK(state.axes[SDL_GAMEPAD_AXIS_RIGHT_TRIGGER] == doctest::Approx(0.5).epsilon(0.02));
    CHECK(controls.stateOf("another") == Controls::GamepadState {});
}

TEST_CASE("gamepads: the ones plugged in or taken out during a game are told") {
    Controls controls;
    const auto news = [&] {
        eachEvent([&](const SDL_Event& event) { controls.handle(event); });
        return controls.takeMessage().text;
    };
    const Pad first;
    {
        const Pad second(false);
        CHECK(news() == "Test pad connected\nPlayer 2");
    }
    CHECK(news() == "Test pad disconnected\nPlayer 2");
    // One that a game finds when it starts isn't news.
    controls.setGame(nullptr, nullptr);
    const Pad third(false);
    CHECK(news().empty());
}

TEST_CASE("bindings: kept as text") {
    CHECK(encodeCodes({29, 40}) == "29,40");
    CHECK(decodeCodes("29,40") == std::vector {29, 40});
    CHECK(decodeCodes("").empty());
    CHECK(decodeCodes("x,-3,29,,29,99999,7,8") == std::vector {29, 7});
}

TEST_CASE("bindings: a key does one thing") {
    for (const auto& defaults : {defaultKeys(), defaultButtons()}) {
        for (int a = 0; a < ACTIONS; a++) for (int b = 0; b < a; b++) {
            if (canShareKeys(Action(a), Action(b))) continue;
            for (const int code : defaults.of(Action(a))) CHECK(std::ranges::count(defaults.of(Action(b)), code) == 0);
        }
    }
    auto keys = defaultKeys();
    const auto* loser = keys.set(Action::A, 0, SDL_SCANCODE_F8);
    REQUIRE(loser != nullptr);
    CHECK(*loser == Action::Screenshot);
    CHECK(keys.of(Action::Screenshot).empty());
    CHECK(keys.of(Action::A) == std::vector<int> {SDL_SCANCODE_F8, SDL_SCANCODE_L});
    CHECK(*keys.set(Action::A, 1, SDL_SCANCODE_X) == Action::B);
    // Still the PlayStation's.
    CHECK(keys.of(Action::Square).front() == SDL_SCANCODE_X);
    CHECK(keys.set(Action::A, 0, SDL_SCANCODE_X) == nullptr);
    CHECK(keys.of(Action::A) == std::vector<int> {SDL_SCANCODE_X});
}

TEST_CASE_FIXTURE(Fixture, "keyboard: the default keys") {
    press(SDL_SCANCODE_Z);
    CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_A});
    // Two keys of the same button: it's held until both are let go.
    press(SDL_SCANCODE_Z, false);
    press(SDL_SCANCODE_RETURN);
    press(SDL_SCANCODE_KP_ENTER);
    press(SDL_SCANCODE_RETURN, false);
    CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_START});
    press(SDL_SCANCODE_KP_ENTER, false);
    CHECK(held[0].empty());
    press(SDL_SCANCODE_LEFT);
    CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_LEFT});
    press(SDL_SCANCODE_W);
    CHECK(sticks[{0, libretrodroid::Input::MOTION_SOURCE_ANALOG_LEFT}] == std::pair(0.0f, -1.0f));
    // The app's shortcuts aren't the game's.
    press(SDL_SCANCODE_LEFT, false);
    press(SDL_SCANCODE_P);
    CHECK(held[0].empty());
}

TEST_CASE_FIXTURE(Fixture, "keyboard: shorter than a frame") {
    controls.handle(key(SDL_SCANCODE_Z, true));
    controls.handle(key(SDL_SCANCODE_Z, false));
    controls.send();
    CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_A});
    controls.send();
    CHECK(held[0].empty());
}

TEST_CASE_FIXTURE(Fixture, "keyboard: Z X C V on PlayStation, on Nintendo 64 and on the others") {
    const std::array keys = {SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_V, SDL_SCANCODE_K, SDL_SCANCODE_J, SDL_SCANCODE_L, SDL_SCANCODE_I};
    const auto buttons = [&](const char* id) {
        controls.setGame(lemuroid::catalog::findSystemById(id), nullptr);
        std::vector<int> pressed;
        for (const auto place : keys) {
            press(place);
            CHECK(held[0].size() == 1);
            pressed.push_back(int(*held[0].begin()));
            press(place, false);
        }
        return pressed;
    };
    constexpr int A = RETRO_DEVICE_ID_JOYPAD_A, B = RETRO_DEVICE_ID_JOYPAD_B, X = RETRO_DEVICE_ID_JOYPAD_X, Y = RETRO_DEVICE_ID_JOYPAD_Y;
    CHECK(buttons("SNES") == std::vector {A, B, Y, X, B, Y, A, X});
    // Cross, Square, Circle, Triangle.
    for (const char* id : {"PSX", "PSP"}) CHECK(buttons(id) == std::vector {B, Y, A, X, B, Y, A, X});
    // The core's A, B and Z; V is nothing there.
    controls.setGame(lemuroid::catalog::findSystemById("N64"), nullptr);
    for (const auto& [place, button] : {std::pair {SDL_SCANCODE_Z, B}, {SDL_SCANCODE_X, Y}, {SDL_SCANCODE_C, int(RETRO_DEVICE_ID_JOYPAD_L2)}}) {
        press(place);
        CHECK(held[0] == Set {button});
        press(place, false);
    }
    press(SDL_SCANCODE_KP_8);
    CHECK(sticks[{0, libretrodroid::Input::MOTION_SOURCE_ANALOG_RIGHT}] == std::pair(0.0f, -1.0f));
    press(SDL_SCANCODE_KP_8, false);
    press(SDL_SCANCODE_UP);
    CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_UP});
}

TEST_CASE_FIXTURE(Fixture, "keyboard: Z X C V B N are A to F in arcade games") {
    constexpr int A = RETRO_DEVICE_ID_JOYPAD_A, B = RETRO_DEVICE_ID_JOYPAD_B, X = RETRO_DEVICE_ID_JOYPAD_X, Y = RETRO_DEVICE_ID_JOYPAD_Y;
    constexpr int L = RETRO_DEVICE_ID_JOYPAD_L, R = RETRO_DEVICE_ID_JOYPAD_R;
    const auto pressed = [&] {
        std::vector<int> buttons;
        for (const auto place : {SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_V, SDL_SCANCODE_B, SDL_SCANCODE_N}) {
            press(place);
            CHECK(held[0].size() == 1);
            buttons.push_back(held[0].empty() ? -1 : int(*held[0].begin()));
            press(place, false);
        }
        return buttons;
    };
    // Metal Slug's: they move a gamepad's buttons, and A stays A here.
    const lemuroid::input::Remaps remaps = {{0, {{A, Y}, {B, A}, {X, Y}, {Y, B}}}};
    for (const auto& given : {lemuroid::input::Remaps {}, remaps}) {
        controls.setGame(lemuroid::catalog::findSystemById("FBNEO"), nullptr, given);
        CHECK(pressed() == std::vector {B, A, Y, X, R, L});
        controls.usePunchesAndKicks();
        CHECK(pressed() == std::vector {Y, X, L, B, A, R});
        controls.setGame(lemuroid::catalog::findSystemById("MAME2003PLUS"), nullptr, given);
        CHECK(pressed() == std::vector {B, A, Y, X, L, R});
    }
    // The others are as anywhere.
    press(SDL_SCANCODE_RETURN);
    CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_START});
    // Named as on the machine.
    press(SDL_SCANCODE_T);
    press(SDL_SCANCODE_C);
    CHECK(controls.takeMessage().text == "Turbo on: C");
}

TEST_CASE_FIXTURE(Fixture, "keyboard: WASD is the stick, or the d-pad on consoles without one") {
    const auto start = [&](const char* id) {
        const auto* system = lemuroid::catalog::findSystemById(id);
        controls.setGame(system, &system->cores.front());
        sticks.clear();
    };
    using libretrodroid::Input;
    for (const auto* id : {"N64", "PSP", "NINTENDO_3DS", "DREAMCAST"}) {
        CAPTURE(id);
        start(id);
        press(SDL_SCANCODE_D);
        CHECK(sticks[{0, Input::MOTION_SOURCE_ANALOG_LEFT}] == std::pair(1.0f, 0.0f));
        CHECK(sticks.count({0, Input::MOTION_SOURCE_DPAD}) == 0);
        press(SDL_SCANCODE_D, false);
        press(SDL_SCANCODE_DOWN);
        CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_DOWN});
        press(SDL_SCANCODE_DOWN, false);
    }
    for (const auto* id : {"NES", "SNES", "GBA", "PSX", "NDS", "FBNEO"}) {
        CAPTURE(id);
        start(id);
        press(SDL_SCANCODE_W);
        CHECK(sticks[{0, Input::MOTION_SOURCE_DPAD}] == std::pair(0.0f, -1.0f));
        press(SDL_SCANCODE_W, false);
        CHECK(sticks[{0, Input::MOTION_SOURCE_DPAD}] == std::pair(0.0f, 0.0f));
        // Shorter than a frame.
        controls.handle(key(SDL_SCANCODE_A, true));
        controls.handle(key(SDL_SCANCODE_A, false));
        controls.send();
        CHECK(sticks[{0, Input::MOTION_SOURCE_DPAD}] == std::pair(-1.0f, 0.0f));
        controls.send();
        CHECK(sticks[{0, Input::MOTION_SOURCE_DPAD}] == std::pair(0.0f, 0.0f));
    }
}

TEST_CASE_FIXTURE(Fixture, "keyboard: changed keys, for player 2") {
    ControlsConfig config;
    config.keyboard.set(Action::B, 0, SDL_SCANCODE_SPACE);
    config.keyboardPlayer = 1;
    controls.setConfig(config);
    press(SDL_SCANCODE_SPACE);
    press(SDL_SCANCODE_X);
    CHECK(held[0].empty());
    CHECK(held[1] == Set {RETRO_DEVICE_ID_JOYPAD_B});
}

TEST_CASE_FIXTURE(Fixture, "a game's .rmp file") {
    controls.setGame(lemuroid::catalog::findSystemById("SNES"), nullptr,
                     lemuroid::input::parseRemaps("input_player1_btn_b = \"8\"\ninput_player1_btn_a = \"0\"\ninput_player1_btn_y = \"-1\"\n"));
    press(SDL_SCANCODE_X);
    CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_A});
    press(SDL_SCANCODE_J);
    CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_A});
    press(SDL_SCANCODE_Z);
    CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_A, RETRO_DEVICE_ID_JOYPAD_B});
}

TEST_CASE("gamepad") {
    Pad pad;
    Fixture fixture;
    auto& controls = fixture.controls;
    const auto play = [&] {
        eachEvent([&](const SDL_Event& event) { controls.handle(event); });
        controls.send();
    };
    pad.trigger(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0);
    pad.trigger(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0);
    play();
    REQUIRE(controls.gamepads().size() == 1);
    CHECK(controls.gamepads().front().id == "1234-5678");
    CHECK(controls.gamepads().front().player == 0);

    SUBCASE("the default buttons") {
        pad.button(SDL_GAMEPAD_BUTTON_SOUTH, true);
        pad.trigger(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 1);
        pad.axis(SDL_GAMEPAD_AXIS_LEFTX, -0.5f);
        pad.axis(SDL_GAMEPAD_AXIS_RIGHTY, 0.1f);
        play();
        CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_B, RETRO_DEVICE_ID_JOYPAD_R2});
        CHECK(sticks[{0, libretrodroid::Input::MOTION_SOURCE_ANALOG_LEFT}].first == doctest::Approx(-0.5).epsilon(0.01));
        // Too little to count.
        CHECK(sticks[{0, libretrodroid::Input::MOTION_SOURCE_ANALOG_RIGHT}] == std::pair(0.0f, 0.0f));
        pad.button(SDL_GAMEPAD_BUTTON_SOUTH, false);
        play();
        CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_R2});
    }
    SUBCASE("changed buttons: a stick as a button, a button as the stick, a shortcut") {
        ControlsConfig config;
        auto& own = config.gamepads["1234-5678"] = defaultButtons();
        own.set(Action::X, 0, axisCode(SDL_GAMEPAD_AXIS_RIGHTX, true));
        own.set(Action::LeftStickRight, 0, SDL_GAMEPAD_BUTTON_NORTH);
        own.set(Action::FastForward, 0, axisCode(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, true));
        controls.setConfig(config);
        pad.axis(SDL_GAMEPAD_AXIS_RIGHTX, 1);
        pad.button(SDL_GAMEPAD_BUTTON_NORTH, true);
        play();
        CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_X});
        CHECK(sticks[{0, libretrodroid::Input::MOTION_SOURCE_ANALOG_LEFT}] == std::pair(1.0f, 0.0f));

        std::vector<std::pair<Action, bool>> asked;
        const auto look = [&] { eachEvent([&](const SDL_Event& event) { if (const auto one = controls.shortcut(event)) asked.push_back(*one); }); };
        for (const float value : {0.3f, 0.7f, 0.55f, 1.0f, 0.0f}) {
            pad.trigger(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, value);
            look();
        }
        CHECK(asked == std::vector {std::pair(Action::FastForward, true), std::pair(Action::FastForward, false)});
    }
    SUBCASE("the guide button opens the menu") {
        pad.button(SDL_GAMEPAD_BUTTON_GUIDE, true);
        std::vector<std::pair<Action, bool>> asked;
        eachEvent([&](const SDL_Event& event) { if (const auto one = controls.shortcut(event)) asked.push_back(*one); });
        CHECK(asked == std::vector {std::pair(Action::Menu, true)});
    }
    SUBCASE("asking for a button") {
        const auto next = [&] {
            std::optional<int> found;
            eachEvent([&](const SDL_Event& event) { if (const auto code = controls.pressed(event)) found = code; });
            return found;
        };
        controls.listen("1234-5678");
        pad.axis(SDL_GAMEPAD_AXIS_LEFTY, -0.4f);
        CHECK_FALSE(next().has_value());
        pad.axis(SDL_GAMEPAD_AXIS_LEFTY, -1);
        CHECK(next() == axisCode(SDL_GAMEPAD_AXIS_LEFTY, false));
        pad.axis(SDL_GAMEPAD_AXIS_LEFTY, 0);
        CHECK_FALSE(next().has_value());
        pad.button(SDL_GAMEPAD_BUTTON_GUIDE, true);
        CHECK(next() == SDL_GAMEPAD_BUTTON_GUIDE);
        // Let go while nobody was looking: it can be pressed again.
        pad.axis(SDL_GAMEPAD_AXIS_LEFTY, -1);
        CHECK(next() == axisCode(SDL_GAMEPAD_AXIS_LEFTY, false));
        pad.axis(SDL_GAMEPAD_AXIS_LEFTY, 0);
        eachEvent([](const SDL_Event&) {});
        controls.listen("1234-5678");
        pad.axis(SDL_GAMEPAD_AXIS_LEFTY, -1);
        CHECK(next() == axisCode(SDL_GAMEPAD_AXIS_LEFTY, false));
        // Still pushed when asked: it isn't the answer.
        controls.listen("1234-5678");
        pad.axis(SDL_GAMEPAD_AXIS_LEFTY, -0.9f);
        CHECK_FALSE(next().has_value());
        controls.listen("another");
        pad.button(SDL_GAMEPAD_BUTTON_BACK, true);
        CHECK_FALSE(next().has_value());
        controls.listen(Controls::ANY);
        pad.button(SDL_GAMEPAD_BUTTON_EAST, true);
        CHECK(next() == SDL_GAMEPAD_BUTTON_EAST);
    }
}

TEST_CASE("gamepads: the pictures of their buttons") {
    CHECK(styleFromName("Logitech Gamepad F310") == "xbox");
    CHECK(styleFromName("Generic X-Box pad") == "xbox");
    CHECK(styleFromName("Hori Fighting Commander PS4") == "playstation");
    CHECK(styleFromName("Sony DualShock 4") == "playstation");
    CHECK(styleFromName("Horipad Nintendo Switch Controller") == "switch");
    CHECK(styleFromName("Tomee SNES Adapter") == "switch");
    CHECK(styleFromName("8BitDo SN30 Pro+") == "switch");
    // Not sure.
    CHECK(styleFromName("PS3/Xbox 360 pad") == "generic");
    CHECK(styleFromName("USB gamepad") == "generic");
    CHECK(styleFromName("") == "generic");

    Pad pad;
    Fixture fixture;
    auto& controls = fixture.controls;
    eachEvent([&](const SDL_Event& event) { controls.handle(event); });
    REQUIRE(controls.gamepads().size() == 1);
    CHECK(controls.gamepads().front().style == "generic");
    ControlsConfig config;
    config.icons = "playstation";
    controls.setConfig(config);
    CHECK(controls.gamepads().front().style == "playstation");
    CHECK(controls.styleOf(pad.id) == "playstation");
}

TEST_CASE("gamepads: the list only adds the ones that SDL doesn't know") {
    REQUIRE(SDL_Init(SDL_INIT_GAMEPAD));
    // A PS4 gamepad, which SDL has, and a made-up one.
    const std::string known = "030000004c050000c405000011010000", added = "03000000efbe0000adde000011010000", buttons = ",Test,a:b9,b:b8,platform:";
    const auto mapping = [](const std::string& id) {
        char* text = SDL_GetGamepadMappingForGUID(SDL_StringToGUID(id.c_str()));
        const std::string result = text != nullptr ? text : "";
        SDL_free(text);
        return result;
    };
    std::string lines = "# Test\n";
    for (const auto& id : {known, added}) lines += id + buttons + SDL_GetPlatform() + ",\n";
    const auto before = mapping(known);
    CHECK(!before.empty());
    CHECK(mapping(added).empty());
    CHECK(addKnownGamepads(lines) == 1);
    CHECK(mapping(known) == before);
    CHECK(mapping(added).find("a:b9") != std::string::npos);
    SDL_Quit();
}

TEST_CASE("players: the free ones, or those the user chose") {
    Pad first;
    Pad second(false);
    Fixture fixture;
    auto& controls = fixture.controls;
    const auto play = [&] {
        eachEvent([&](const SDL_Event& event) { controls.handle(event); });
        controls.send();
    };
    const auto players = [&] {
        std::vector<int> all;
        for (const auto& pad : controls.gamepads()) all.push_back(pad.player);
        return all;
    };
    play();
    REQUIRE(controls.gamepads().size() == 2);
    // The same kind, and told apart.
    CHECK(controls.gamepads()[0].id == controls.gamepads()[1].id);
    CHECK(controls.gamepads()[0].key == "1234-5678-1");
    CHECK(controls.gamepads()[1].key == "1234-5678-2");
    CHECK(players() == std::vector {0, 1});

    ControlsConfig config;
    config.players["1234-5678-2"] = 0;
    controls.setConfig(config);
    CHECK(players() == std::vector {1, 0});
    second.button(SDL_GAMEPAD_BUTTON_SOUTH, true);
    std::string used;
    eachEvent([&](const SDL_Event& event) { if (const auto one = controls.used(event); !one.empty()) used = one; controls.handle(event); });
    controls.send();
    CHECK(used == "1234-5678-2");
    CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_B});
    CHECK(held[1].empty());

    // Both the same player.
    config.players["1234-5678-1"] = 0;
    controls.setConfig(config);
    CHECK(players() == std::vector {0, 0});
    held.clear();
    second.button(SDL_GAMEPAD_BUTTON_SOUTH, false);
    second.button(SDL_GAMEPAD_BUTTON_EAST, true);
    first.button(SDL_GAMEPAD_BUTTON_NORTH, true);
    play();
    CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_A, RETRO_DEVICE_ID_JOYPAD_X});

    // One that isn't used.
    config.players["1234-5678-1"] = Controls::NOBODY;
    controls.setConfig(config);
    held.clear();
    first.button(SDL_GAMEPAD_BUTTON_NORTH, false);
    first.button(SDL_GAMEPAD_BUTTON_WEST, true);
    first.button(SDL_GAMEPAD_BUTTON_GUIDE, true);
    eachEvent([&](const SDL_Event& event) { CHECK_FALSE(controls.shortcut(event)); controls.handle(event); });
    controls.send();
    CHECK(held[0].empty());

    // Back to automatic.
    controls.setConfig({});
    CHECK(players() == std::vector {1, 0});
}

TEST_CASE_FIXTURE(Fixture, "a keyboard for each player") {
    ControlsConfig config;
    config.keyboardPlayer = 1;
    controls.setConfig(config);
    // The same key on both, at once.
    auto other = key(SDL_SCANCODE_X, true);
    other.key.which = Controls::keyboardOf(0);
    controls.handle(other);
    press(SDL_SCANCODE_X);
    CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_B});
    CHECK(held[1] == Set {RETRO_DEVICE_ID_JOYPAD_B});
    press(SDL_SCANCODE_X, false);
    CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_B});
    CHECK(held[1].empty());
    // The main one is nobody's: the other still plays.
    config.keyboardPlayer = Controls::NOBODY;
    controls.setConfig(config);
    held.clear();
    controls.handle(other);
    press(SDL_SCANCODE_Z);
    CHECK(held[0] == Set {RETRO_DEVICE_ID_JOYPAD_B});
    CHECK(held[1].empty());
}

TEST_CASE("touch controls: buttons that turbo looks at, and the number keypad") {
    held.clear();
    sticks.clear();
    Controls controls;
    // The game's A is on B.
    controls.setGame(nullptr, nullptr, {{0, {{0, 8}}}});
    CHECK(controls.turboButtons() == 0);
    controls.touchTurbo(true);
    CHECK(controls.turboButtons() == 0xFFFF);
    controls.touchButton(0, true);
    controls.send();
    CHECK(held[0].empty());
    CHECK(controls.takeMessage().text == "Turbo on: A");
    controls.touchButton(0, false);
    controls.touchTurbo(false);
    controls.send();
    // Both send A.
    CHECK(controls.turboButtons() == (1u << 0 | 1u << 8));

    // A tap shorter than a frame.
    controls.touchButton(0, true);
    controls.touchButton(0, false);
    controls.send();
    CHECK(held[0] == Set {8});
    controls.send();
    CHECK(held[0].empty());

    // As they are, whatever the remaps.
    controls.keypadButton(0, true);
    controls.keypadStick(false, 0, -1);
    controls.send();
    CHECK(held[0] == Set {0});
    CHECK(sticks[{0, libretrodroid::Input::MOTION_SOURCE_ANALOG_RIGHT}] == std::pair(0.0f, -1.0f));
    controls.releaseAll();
    controls.send();
    CHECK(controls.turboButtons() != 0);
}

TEST_CASE("Turbo: held with a button, it turns that button's on; then it repeats while held") {
    held.clear();
    Controls controls;
    controls.setGame(nullptr, nullptr);
    const auto press = [&](SDL_Scancode place, bool down) {
        controls.handle(key(place, down));
        controls.send();
    };
    press(SDL_SCANCODE_T, true);
    press(SDL_SCANCODE_Z, true);
    // The game doesn't get the press that turns it on.
    CHECK(held[0].empty());
    CHECK(controls.takeMessage().text == "Turbo on: A");
    const auto kept = controls.turboChanged();
    REQUIRE(kept);
    CHECK(*kept == "0:8");
    CHECK_FALSE(controls.turboChanged());
    press(SDL_SCANCODE_Z, false);
    press(SDL_SCANCODE_T, false);

    // Another button is as always; this one comes and goes.
    press(SDL_SCANCODE_X, true);
    press(SDL_SCANCODE_Z, true);
    int changes = 0;
    bool was = held[0].count(8) > 0;
    CHECK(was);
    for (int i = 0; i < 40; i++) {
        SDL_Delay(10);
        controls.send();
        CHECK(held[0].count(0) == 1);
        const bool is = held[0].count(8) > 0;
        changes += is != was;
        was = is;
    }
    CHECK(changes >= 4);
    CHECK(changes <= 10);
    press(SDL_SCANCODE_Z, false);
    CHECK(held[0] == Set {0});
    press(SDL_SCANCODE_X, false);

    // The next time it's still on, and can be turned off.
    controls.setGame(nullptr, nullptr, {}, *kept);
    press(SDL_SCANCODE_T, true);
    press(SDL_SCANCODE_Z, true);
    CHECK(controls.takeMessage().text == "Turbo off: A");
    CHECK(controls.turboChanged() == std::string());
}
