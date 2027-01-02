// SPDX-License-Identifier: GPL-3.0-or-later
// The touch controls: layouts, fingers and drawing.

#include <cmath>
#include <random>
#include <set>

#include "doctest.h"
#include "touch/engine.h"
#include "touch/layout.h"
#include "touch/skin.h"

using namespace lemuroid::touch;
namespace b = lemuroid::touch::button;
using b::mask;

namespace {

Screen phone(bool landscape = true) {
    Screen screen;
    screen.density = 3;
    screen.width = landscape ? 2673 : 1233;
    screen.height = landscape ? 1233 : 2673;
    screen.landscape = landscape;
    screen.fastForwardButton = screen.turboButton = true;
    return screen;
}

Engine engineFor(const std::string& controller, const Screen& screen = phone()) {
    Engine engine;
    engine.setLayout(layOut(controller, screen), screen.density);
    return engine;
}

const Control& control(const Engine& engine, uint32_t buttons) {
    for (const auto& control : engine.layout().controls) {
        for (const auto& spot : control.spots) {
            if (spot.buttons == buttons) return control;
        }
    }
    FAIL("no such button");
    return engine.layout().controls[0];
}

const Spot& spot(const Engine& engine, uint32_t buttons) {
    for (const auto& spot : control(engine, buttons).spots) {
        if (spot.buttons == buttons) return spot;
    }
    return control(engine, buttons).spots[0];
}

Point middle(const Engine& engine, uint32_t buttons) {
    const auto& rect = spot(engine, buttons).rect;
    return {rect.centerX(), rect.centerY()};
}

const Control& dpad(const Engine& engine) { return engine.layout().controls[0]; }

/** On the d-pad (or a stick), [distance] radiuses out at [degrees] (0 right, 90 up). */
Point at(const Control& control, float degrees, float distance = 0.6f) {
    const float radius = control.rect.width() / 2 * distance, angle = degrees * 3.14159265f / 180;
    return {control.rect.centerX() + radius * std::cos(angle), control.rect.centerY() - radius * std::sin(angle)};
}

} // namespace

TEST_CASE("Genesis: A, B, C and X, Y, Z from left to right, as the core reads them") {
    for (bool landscape : {false, true}) {
        for (const std::string name : {"GENESIS_3", "GENESIS_6"}) {
            const auto engine = engineFor(name, phone(landscape));
            CHECK(spot(engine, mask(b::Y)).label == "A");
            CHECK(spot(engine, mask(b::B)).label == "B");
            CHECK(spot(engine, mask(b::A)).label == "C");
            CHECK(middle(engine, mask(b::Y)).x < middle(engine, mask(b::B)).x);
            CHECK(middle(engine, mask(b::B)).x < middle(engine, mask(b::A)).x);
        }
        const auto six = engineFor("GENESIS_6", phone(landscape));
        CHECK(middle(six, mask(b::L1)).x < middle(six, mask(b::X)).x);
        CHECK(middle(six, mask(b::X)).x < middle(six, mask(b::R1)).x);
    }
}

TEST_CASE("Touch layouts: every controller, on every kind of screen") {
    CHECK(controllerNames().size() == 31);
    for (const auto& name : controllerNames()) {
        CAPTURE(name);
        for (bool landscape : {false, true}) {
            for (float size : {0.0f, 0.5f, 1.0f}) {
                for (float rotation : {0.0f, 1.0f}) {
                    Screen screen = phone(landscape);
                    screen.settings.scale = size;
                    screen.settings.rotation = rotation;
                    screen.overGame = name != "MELONDS" && name != "NINTENDO_3DS";
                    const auto layout = layOut(name, screen);
                    REQUIRE(layout.controls.size() >= 5);
                    CHECK(layout.controls.size() <= 40);
                    CHECK(layout.viewport.width() > 0);
                    CHECK(layout.viewport.height() > 0);
                    for (size_t i = 0; i < layout.controls.size(); i++) {
                        const auto& c = layout.controls[i];
                        CHECK(c.rect.left >= 0);
                        CHECK(c.rect.top >= 0);
                        CHECK(c.rect.right <= screen.width);
                        CHECK(c.rect.bottom <= screen.height);
                        CHECK(c.rect.width() == doctest::Approx(c.rect.height()));
                        // Nothing gets too small to press (Start on a short phone, with everything at its smallest).
                        CHECK(c.rect.width() >= 28 * screen.density);
                        for (size_t j = 0; j < i; j++) CHECK(layout.controls[j].key != c.key);
                    }
                    // Both dials have the same size.
                    const auto& left = layout.controls[0];
                    for (const auto& c : layout.controls) {
                        if (c.key == 100) CHECK(c.rect.width() == doctest::Approx(left.rect.width()));
                    }
                }
            }
        }
    }
    CHECK(layOut("NOPE", phone()).controls.empty());
}

TEST_CASE("The buttons of each controller, for a list") {
    CHECK(buttonsOf("nothing").buttons.empty());
    const auto nes = buttonsOf("NES").buttons;
    REQUIRE(nes.size() >= 2);
    CHECK(nes[0].label == "A");
    CHECK(nes[1].label == "B");
    CHECK_FALSE(buttonsOf("GBA").leftStick);
    const auto n64 = buttonsOf("N64");
    CHECK(n64.leftStick);
    CHECK(n64.cButtons);
    const auto sony = buttonsOf("PSX_DUALSHOCK");
    CHECK(sony.leftStick);
    CHECK(sony.rightStick);
    CHECK_FALSE(sony.cButtons);
    CHECK(sony.buttons.front().icon == Icon::Cross);
    const auto dreamcast = buttonsOf("DREAMCAST");
    const auto called = [&](int id) { return std::ranges::find(dreamcast.buttons, id, &ButtonName::id)->label; };
    REQUIRE(dreamcast.buttons.size() == 7);
    CHECK(called(b::B) == "A");
    CHECK(called(b::A) == "B");
    CHECK(called(b::Y) == "X");
    CHECK(called(b::X) == "Y");
    CHECK(called(b::L2) == "L");
    CHECK(called(b::R2) == "R");
    CHECK(dreamcast.leftStick);
    CHECK_FALSE(dreamcast.rightStick);
    CHECK(signOf("DREAMCAST", b::B) == "A");
    CHECK(signOf("PSX_DUALSHOCK", b::A) == "\u25CB");
    CHECK(signOf("PSX_DUALSHOCK", b::L1) == "L1");
    CHECK(signOf("GBA", b::X).empty());
    CHECK(signOf("nothing", b::A).empty());
    // The right one is I.
    CHECK(buttonsOf("PCE").buttons.front().id == b::A);
    CHECK(buttonsOf("PCE").buttons.front().label == "I");
    CHECK(buttonsOf("VIRTUALBOY").rightStick);
    CHECK_FALSE(buttonsOf("VIRTUALBOY").cButtons);
    CHECK(buttonsOf("WS_LANDSCAPE").buttons.size() == 7);
    for (const auto& name : controllerNames()) {
        std::set<int> ids;
        for (const auto& button : buttonsOf(name).buttons) CHECK(ids.insert(button.id).second);
        CHECK_MESSAGE(!ids.empty(), name);
    }
}

TEST_CASE("Touch layouts: Start and Select are level with each other; one alone goes down with its dial") {
    for (const bool landscape : {false, true}) {
        const auto screen = phone(landscape);
        const auto top = [&](const char* controller, uint32_t button) {
            for (const auto& control : layOut(controller, screen).controls) {
                for (const auto& spot : control.spots) if (spot.buttons == button) return control.rect.top;
            }
            FAIL(controller);
            return 0.0f;
        };
        for (const char* both : {"PSP", "NINTENDO_3DS", "PSX", "SNES", "VIRTUALBOY"}) {
            CAPTURE(both);
            CHECK(std::abs(top(both, mask(b::START)) - top(both, mask(b::SELECT))) < 2);
        }
        // As far above R as with a Select on the other side of a dial that isn't let down.
        const float dreamcast = top("DREAMCAST", mask(b::R2)) - top("DREAMCAST", mask(b::START));
        const float psp = top("PSP", mask(b::R1)) - top("PSP", mask(b::START));
        CHECK(psp > dreamcast + 50);
        if (!landscape) CHECK(std::abs(dreamcast) < 40);
    }
}

TEST_CASE("Touch: the second d-pads of WonderSwan and Virtual Boy") {
    Engine swan = engineFor("WS_LANDSCAPE", phone());
    const auto y1 = spot(swan, mask(b::R2));
    CHECK(y1.label == "Y1");
    swan.down(0, y1.rect.centerX(), y1.rect.centerY(), 0);
    CHECK(swan.pad().buttons == mask(b::R2));

    // Virtual Boy's is the right stick.
    Engine virtualBoy = engineFor("VIRTUALBOY", phone());
    for (const auto& control : virtualBoy.layout().controls) {
        if (control.kind != Control::Kind::Cross || control.key == dpad(virtualBoy).key) continue;
        const auto right = at(control, 0);
        virtualBoy.down(0, right.x, right.y, 0);
    }
    CHECK(virtualBoy.pad().rightX == doctest::Approx(1));
    CHECK(virtualBoy.pad().leftX == 0);
    CHECK(virtualBoy.pad().buttons == 0);
}

TEST_CASE("Touch layouts: no controls, the whole screen for the game") {
    Screen screen = phone();
    screen.controlsVisible = false;
    screen.topInset = 90;
    const auto layout = layOut("MELONDS", screen);
    CHECK(layout.controls.empty());
    CHECK(layout.panels.empty());
    CHECK(layout.touchscreen);
    CHECK(layout.viewport == Rect{0, 90, 2673, 1233});
}

TEST_CASE("Touch layouts: portrait keeps the game above the controls") {
    const auto layout = layOut("SNES", phone(false));
    REQUIRE(layout.panels.size() == 1);
    CHECK(layout.panels[0].top == layout.viewport.bottom);
    for (const auto& c : layout.controls) CHECK(c.rect.top >= layout.viewport.bottom);
}

TEST_CASE("Touch layouts: arcade buttons are named after what they send") {
    Screen screen = phone();
    screen.remaps[b::A] = b::Y;
    screen.remaps[b::X] = -1;
    const auto engine = engineFor("ARCADE_4", screen);
    CHECK(spot(engine, mask(b::A)).label == "C");
    CHECK(spot(engine, mask(b::B)).label == "A");
    CHECK(spot(engine, mask(b::X)).label == "");
    // Other controllers keep their own names.
    CHECK(spot(engineFor("SNES", screen), mask(b::A)).label == "A");
}

TEST_CASE("Touch: press and release") {
    auto engine = engineFor("SNES");
    const auto a = middle(engine, mask(b::A));
    auto changes = engine.down(0, a.x, a.y, 0);
    CHECK(changes.pad);
    CHECK(changes.look);
    CHECK(changes.pressFeedback);
    CHECK(changes.appPressed == 0);
    CHECK(engine.pad().buttons == mask(b::A));
    CHECK_FALSE(engine.move(0, a.x + 1, a.y).pad);
    changes = engine.up(0);
    CHECK(changes.pad);
    CHECK(changes.releaseFeedback);
    CHECK_FALSE(changes.pressFeedback);
    CHECK(engine.pad().buttons == 0);
    // Unknown fingers and repeated events do nothing.
    CHECK_FALSE(engine.up(0).pad);
    CHECK_FALSE(engine.up(99).pad);
    CHECK_FALSE(engine.down(-1, a.x, a.y, 0).pad);
    CHECK_FALSE(engine.move(5, a.x, a.y).pad);
}

TEST_CASE("Touch: a spot between two buttons presses both, and fingers slide between buttons") {
    auto engine = engineFor("SNES");
    const auto both = middle(engine, mask(b::A) | mask(b::B));
    engine.down(0, both.x, both.y, 0);
    CHECK(engine.pad().buttons == (mask(b::A) | mask(b::B)));
    const auto y = middle(engine, mask(b::Y));
    engine.move(0, y.x, y.y);
    CHECK(engine.pad().buttons == mask(b::Y));
    // Two fingers on the same circle.
    const auto a = middle(engine, mask(b::A));
    engine.down(1, a.x, a.y, 0);
    CHECK(engine.pad().buttons == (mask(b::Y) | mask(b::A)));
    engine.up(0);
    CHECK(engine.pad().buttons == mask(b::A));
}

TEST_CASE("Touch: fingers slide from a button to a shoulder, never to Start or the menu") {
    auto engine = engineFor("SNES");
    const auto a = middle(engine, mask(b::A)), r = middle(engine, mask(b::R1));
    engine.down(0, a.x, a.y, 0);
    engine.move(0, r.x, r.y);
    CHECK(engine.pad().buttons == mask(b::R1));
    engine.move(0, a.x, a.y);
    CHECK(engine.pad().buttons == mask(b::A));
    for (int other : {b::START, b::MENU}) {
        const auto p = middle(engine, mask(other));
        const auto changes = engine.move(0, p.x, p.y);
        CHECK(changes.appPressed == 0);
        CHECK((engine.pad().buttons & mask(b::START)) == 0);
        // It keeps one of the face buttons wherever it goes.
        CHECK(engine.pad().buttons != 0);
    }
}

TEST_CASE("Touch: near misses press the nearest button, except beside a touchscreen's buttons") {
    auto engine = engineFor("SNES");
    const auto& r = control(engine, mask(b::R1)).rect;
    const float x = r.right + 3 * 6, y = r.centerY();
    engine.down(0, x, y, 0);
    CHECK(engine.pad().buttons == mask(b::R1));
    engine.up(0);
    engine.down(0, r.right + 3 * 40, y, 0);
    CHECK(engine.pad().buttons == 0);
    Point touch;
    CHECK(engine.screenTouch(touch));
    // Sliding onto a button from there presses it.
    engine.move(0, r.centerX(), y);
    CHECK(engine.pad().buttons == mask(b::R1));
    CHECK_FALSE(engine.screenTouch(touch));

    Screen screen = phone();
    screen.overGame = false;
    auto ds = engineFor("MELONDS", screen);
    const auto& dsR = control(ds, mask(b::R1)).rect;
    ds.down(0, dsR.right + 3 * 6, dsR.centerY(), 0);
    CHECK(ds.pad().buttons == 0);
    CHECK(ds.screenTouch(touch));
    CHECK(touch.x == dsR.right + 3 * 6);
    ds.move(0, dsR.centerX(), dsR.centerY());
    CHECK(ds.pad().buttons == 0);
    CHECK(ds.screenTouch(touch));
    // A second finger plays on, and the first still draws.
    const auto a = middle(ds, mask(b::A));
    ds.down(1, a.x, a.y, 0);
    CHECK(ds.pad().buttons == mask(b::A));
    CHECK(ds.screenTouch(touch));
    ds.up(0);
    CHECK_FALSE(ds.screenTouch(touch));

    // The menu doesn't open by a slip.
    const auto& menu = control(engine, mask(b::MENU)).rect;
    engine.cancel();
    CHECK(engine.down(0, menu.centerX(), menu.top - 3, 0).appPressed == 0);
}

TEST_CASE("Touch: d-pad directions, diagonals and the middle") {
    auto engine = engineFor("SNES");
    const auto& pad = dpad(engine);
    const std::pair<float, uint32_t> directions[] = {
            {0, mask(b::RIGHT)},  {45, mask(b::RIGHT) | mask(b::UP)},  {90, mask(b::UP)},    {135, mask(b::UP) | mask(b::LEFT)},
            {180, mask(b::LEFT)}, {225, mask(b::LEFT) | mask(b::DOWN)}, {270, mask(b::DOWN)}, {315, mask(b::DOWN) | mask(b::RIGHT)},
    };
    for (auto [degrees, expected] : directions) {
        CAPTURE(degrees);
        const auto p = at(pad, degrees);
        engine.down(0, p.x, p.y, 0);
        CHECK(engine.pad().buttons == expected);
        engine.up(0);
        CHECK(engine.pad().buttons == 0);
    }
    engine.down(0, pad.rect.centerX(), pad.rect.centerY(), 0);
    CHECK(engine.pad().buttons == 0);
    // The thumb can't fall off: it keeps steering outside the circle, even over other buttons.
    const auto far = at(pad, 90, 3);
    engine.move(0, far.x, far.y);
    CHECK(engine.pad().buttons == mask(b::UP));
    engine.move(0, middle(engine, mask(b::L1)).x, middle(engine, mask(b::L1)).y);
    CHECK((engine.pad().buttons & mask(b::L1)) == 0);
    CHECK((engine.pad().buttons & mask(b::UP)) != 0);
}

TEST_CASE("Touch: a thumb on the edge between two directions doesn't flicker") {
    auto engine = engineFor("SNES");
    const auto& pad = dpad(engine);
    // The edge between right and up-right is at 27 degrees.
    auto p = at(pad, 25);
    engine.down(0, p.x, p.y, 0);
    int flips = 0;
    for (int i = 0; i < 50; i++) {
        p = at(pad, i % 2 == 0 ? 29.0f : 25.0f);
        if (engine.move(0, p.x, p.y).pad) flips++;
    }
    CHECK(flips == 0);
    p = at(pad, 33);
    CHECK(engine.move(0, p.x, p.y).pad);
    CHECK(engine.pad().buttons == (mask(b::RIGHT) | mask(b::UP)));
}

TEST_CASE("Touch: sticks centre where they're touched") {
    auto engine = engineFor("PSP");
    const Control* stick = nullptr;
    for (const auto& c : engine.layout().controls) {
        if (c.kind == Control::Kind::Stick) stick = &c;
    }
    REQUIRE(stick != nullptr);
    const float radius = stick->rect.width() / 2;
    const auto start = at(*stick, 200, 0.4f);
    CHECK(engine.down(0, start.x, start.y, 1000).pressFeedback);
    CHECK(engine.pad() == Engine::Pad{});
    engine.move(0, start.x + radius / 2, start.y);
    CHECK(engine.pad().leftX > 0.45f);
    CHECK(engine.pad().leftX < 0.75f);
    CHECK(engine.pad().leftY == doctest::Approx(0));
    // libretro's y goes down.
    engine.move(0, start.x, start.y + radius * 2);
    CHECK(engine.pad().leftY == doctest::Approx(1));
    // A full diagonal reaches both ends.
    engine.move(0, start.x + radius * 2, start.y - radius * 2);
    CHECK(engine.pad().leftX == doctest::Approx(1).epsilon(0.01));
    CHECK(engine.pad().leftY == doctest::Approx(-1).epsilon(0.01));
    // Far outside, the direction stays the finger's own.
    engine.move(0, start.x + radius * 9, start.y - radius * 2);
    CHECK(engine.pad().leftX > 0.95f);
    CHECK(engine.pad().leftY > -0.35f);
    engine.up(0);
    CHECK(engine.pad() == Engine::Pad{});

    // Two quick taps hold the stick's button.
    auto dual = engineFor("PSX_DUALSHOCK");
    for (const auto& c : dual.layout().controls) {
        if (c.kind != Control::Kind::Stick) continue;
        const uint32_t press = c.direction == Direction::LeftStick ? mask(b::L3) : mask(b::R3);
        dual.down(0, c.rect.centerX(), c.rect.centerY(), 1000);
        CHECK(dual.pad().buttons == 0);
        dual.up(0);
        dual.down(0, c.rect.centerX(), c.rect.centerY(), 1150);
        CHECK(dual.pad().buttons == press);
        dual.up(0);
        dual.down(0, c.rect.centerX(), c.rect.centerY(), 1400);
        CHECK(dual.pad().buttons == 0);
        dual.up(0);
    }
}

TEST_CASE("Touch: N64 C-buttons push the right stick, arcade d-pads the left one too") {
    auto engine = engineFor("N64");
    for (const auto& c : engine.layout().controls) {
        if (c.kind != Control::Kind::Cross || c.direction != Direction::RightStick) continue;
        const auto up = at(c, 60); // no diagonals here
        engine.down(0, up.x, up.y, 0);
        CHECK(engine.pad().rightX == 0);
        CHECK(engine.pad().rightY == -1);
        CHECK(engine.pad().buttons == 0);
        engine.up(0);
    }
    auto arcade = engineFor("ARCADE_4");
    const auto left = at(dpad(arcade), 180);
    arcade.down(0, left.x, left.y, 0);
    CHECK(arcade.pad().buttons == mask(b::LEFT));
    CHECK(arcade.pad().leftX == -1);
}

TEST_CASE("Touch: remaps, and buttons the app takes") {
    auto engine = engineFor("SNES");
    const auto a = middle(engine, mask(b::A)), x = middle(engine, mask(b::X)), y = middle(engine, mask(b::Y));
    std::array<int8_t, 16> remaps;
    for (int i = 0; i < 16; i++) remaps[i] = static_cast<int8_t>(i);
    remaps[b::A] = b::X;
    remaps[b::Y] = -1;
    engine.setRemaps(remaps);
    engine.down(0, a.x, a.y, 0);
    CHECK(engine.pad().buttons == mask(b::X));
    // Two buttons that press the same one: it's let go with the last of them.
    engine.down(1, x.x, x.y, 0);
    engine.up(0);
    CHECK(engine.pad().buttons == mask(b::X));
    engine.up(1);
    CHECK(engine.pad().buttons == 0);
    engine.down(0, y.x, y.y, 0);
    CHECK(engine.pad().buttons == 0);
    engine.up(0);

    // Turbo: the app gets it, and its release too even if turbo is turned off meanwhile.
    engine.setAppButtons(mask(b::A));
    auto changes = engine.down(0, a.x, a.y, 0);
    CHECK(changes.appPressed == mask(b::A));
    CHECK(engine.pad().buttons == 0);
    CHECK(changes.pressFeedback);
    engine.setAppButtons(0);
    CHECK(engine.up(0).appReleased == mask(b::A));
    // One pressed as usual is let go as usual.
    engine.down(0, x.x, x.y, 0);
    engine.setAppButtons(mask(b::X));
    CHECK(engine.up(0).appReleased == 0);
    CHECK(engine.pad().buttons == 0);

    const auto menu = middle(engine, mask(b::MENU));
    CHECK(engine.down(0, menu.x, menu.y, 0).appPressed == mask(b::MENU));
    CHECK(engine.cancel().appReleased == mask(b::MENU));
}

TEST_CASE("Touch: tilt plays the controls, and a finger wins over it") {
    auto engine = engineFor("PSP");
    auto changes = engine.setTilt({.dpad = true, .x = 1, .y = 1});
    CHECK(engine.pad().buttons == (mask(b::RIGHT) | mask(b::UP)));
    CHECK_FALSE(changes.pressFeedback);
    CHECK(engine.look(0).pressed == (mask(b::RIGHT) | mask(b::UP)));
    const auto left = at(dpad(engine), 180);
    engine.down(0, left.x, left.y, 0);
    CHECK(engine.pad().buttons == mask(b::LEFT));
    engine.cancel();
    engine.setTilt({.stick = 1, .x = 0.5f, .y = 0.25f});
    CHECK(engine.pad().buttons == 0);
    CHECK(engine.pad().leftX == 0.5f);
    CHECK(engine.pad().leftY == -0.25f);
    changes = engine.setTilt({.buttons = mask(b::L1)});
    CHECK(engine.pad().buttons == mask(b::L1));
    CHECK(engine.pad().leftX == 0);
    CHECK_FALSE(changes.pressFeedback);
    const auto a = middle(engine, mask(b::A));
    CHECK(engine.down(0, a.x, a.y, 0).pressFeedback);
    CHECK(engine.up(0).releaseFeedback);
    changes = engine.setTilt({});
    CHECK(engine.pad() == Engine::Pad{});
    CHECK_FALSE(changes.releaseFeedback);
}

TEST_CASE("Touch: a finger on an arcade d-pad wins over a stick's tilt") {
    auto engine = engineFor("ARCADE_4");
    engine.setTilt({.stick = 1, .x = 1});
    CHECK(engine.pad().leftX == doctest::Approx(1));
    const auto left = middle(engine, mask(b::LEFT));
    engine.down(0, left.x, left.y, 0);
    CHECK(engine.pad().leftX == doctest::Approx(-1));
    engine.up(0);
    CHECK(engine.pad().leftX == doctest::Approx(1));
}

TEST_CASE("Touch layouts: tiny windows and damaged settings give finite layouts") {
    const float nan = std::nanf(""), inf = INFINITY;
    for (const auto& name : controllerNames()) {
        for (const bool landscape : {false, true}) {
            for (const float size : {1.0f, 90.0f, 400.0f, 1200.0f}) {
                for (const float bad : {0.5f, -7.0f, 1e30f, nan, inf}) {
                    Screen screen = phone(landscape);
                    screen.width = size;
                    screen.height = landscape ? size / 2 : size * 2;
                    screen.topInset = 80;
                    screen.overGame = false;
                    screen.settings = {.scale = bad, .rotation = bad, .marginX = bad, .marginY = bad};
                    const auto layout = layOut(name, screen);
                    CHECK(layout.viewport.width() >= 0);
                    CHECK(layout.viewport.height() >= 0);
                    for (const auto& c : layout.controls) {
                        CHECK(std::isfinite(c.rect.left + c.rect.top + c.rect.right + c.rect.bottom));
                    }
                }
            }
        }
    }
}

TEST_CASE("Touch: the layout can change under held fingers") {
    Screen screen = phone();
    auto engine = engineFor("SNES", screen);
    const auto a = middle(engine, mask(b::A));
    engine.down(0, a.x, a.y, 0);
    screen.settings.scale = 0;
    engine.setLayout(layOut("SNES", screen), screen.density);
    CHECK(engine.pad().buttons == mask(b::A));
    // Another controller: what it doesn't have is let go.
    screen.controlsVisible = false;
    CHECK(engine.setLayout(layOut("SNES", screen), screen.density).pad);
    CHECK(engine.pad().buttons == 0);
    CHECK_FALSE(engine.move(0, a.x + 5, a.y).pad);
}

TEST_CASE("Touch: the number keypad is on top, over the picture") {
    Screen screen = phone();
    screen.keypadButton = true;
    screen.keypad = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "*", "0", "#"};
    auto engine = engineFor("ATARI7800", screen);
    REQUIRE(engine.layout().keypad.has_value());
    CHECK(engine.layout().keypad->centerX() == doctest::Approx(engine.layout().viewport.centerX()).epsilon(0.01));
    const auto five = middle(engine, mask(b::KEYPAD_FIRST + 4));
    CHECK(engine.down(0, five.x, five.y, 0).appPressed == mask(b::KEYPAD_FIRST + 4));
    CHECK(engine.pad().buttons == 0);
    CHECK(engine.up(0).appReleased == mask(b::KEYPAD_FIRST + 4));
}

TEST_CASE("Touch: random fingers never leave anything pressed") {
    std::mt19937 random(1);
    for (const auto& name : controllerNames()) {
        CAPTURE(name);
        Screen screen = phone(random() % 2 == 0);
        auto engine = engineFor(name, screen);
        std::uniform_real_distribution<float> x(-50, screen.width + 50), y(-50, screen.height + 50);
        for (int i = 0; i < 3000; i++) {
            const int finger = static_cast<int>(random() % 6);
            switch (random() % 8) {
                case 0: case 1: engine.down(finger, x(random), y(random), i * 16); break;
                case 2: engine.up(finger); break;
                case 3:
                    if (random() % 20 == 0) {
                        screen.settings.scale = static_cast<float>(random() % 11) / 10;
                        engine.setLayout(layOut(name, screen), screen.density);
                    }
                    break;
                default: engine.move(finger, x(random), y(random));
            }
            const auto& pad = engine.pad();
            CHECK(std::abs(pad.leftX) <= 1.001f);
            CHECK(std::abs(pad.rightY) <= 1.001f);
            // Opposite directions never go together.
            CHECK((pad.buttons & (mask(b::LEFT) | mask(b::RIGHT))) != (mask(b::LEFT) | mask(b::RIGHT)));
            CHECK((pad.buttons & (mask(b::UP) | mask(b::DOWN))) != (mask(b::UP) | mask(b::DOWN)));
        }
        for (int finger = 0; finger < 6; finger++) engine.up(finger);
        CHECK(engine.pad() == Engine::Pad{});
        for (size_t i = 0; i < engine.layout().controls.size(); i++) CHECK(engine.look(i) == Engine::Look{});
    }
}

TEST_CASE("Touch: drawing") {
    auto engine = engineFor("SNES");
    std::vector<Shape> shapes, pressed;
    draw(engine, lemuroidClassic(), 3, 1, {}, shapes);
    const auto names = labels(engine.layout());
    CHECK(names == std::vector<std::string>{"L", "A", "B", "Y", "X", "R"});
    int found = 0;
    for (const auto& shape : shapes) {
        if (shape.kind != Shape::Kind::Label) continue;
        REQUIRE(shape.asset < static_cast<int>(names.size()));
        if (names[shape.asset] == "A") {
            found++;
            CHECK(shape.color == 0x80000000);
            CHECK(shape.rect.centerX() == doctest::Approx(middle(engine, mask(b::A)).x));
        }
    }
    CHECK(found == 1);

    // Pressed: the same shapes, two colours changed (the button and its label).
    const auto a = middle(engine, mask(b::A));
    engine.down(0, a.x, a.y, 0);
    draw(engine, lemuroidClassic(), 3, 1, {}, pressed);
    REQUIRE(pressed.size() == shapes.size());
    int different = 0;
    for (size_t i = 0; i < shapes.size(); i++) different += shapes[i].color != pressed[i].color ? 1 : 0;
    CHECK(different == 2);

    // Turbo and switches that are on get a halo.
    draw(engine, lemuroidClassic(), 3, 1, {.turbo = mask(b::A), .active = mask(b::FAST_FORWARD)}, pressed);
    CHECK(pressed.size() == shapes.size() + 2);
    // Half see-through.
    draw(engine, lemuroidClassic(), 3, 0.5f, {}, pressed);
    for (size_t i = 0; i < shapes.size(); i++) CHECK((pressed[i].color >> 24) <= (shapes[i].color >> 24) / 2 + 1);
}
