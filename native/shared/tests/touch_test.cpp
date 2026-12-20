// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "touch/tilt.h"
#include "touch/touchsettings.h"

#include <cmath>

using namespace lemuroid::touch;

TEST_CASE("Touch controller settings") {
    CHECK(preferenceKey("GENESIS_6", Orientation::Landscape) == "touch_controller_settings_GENESIS_6_1");
    CHECK(preferenceKey("NES", Orientation::Portrait) == "touch_controller_settings_NES_0");

    auto defaults = defaultSettings(10, 48, 24);
    CHECK(defaults.scale == DEFAULT_SCALE);
    CHECK(defaults.marginX == doctest::Approx(0.5));
    CHECK(defaults.marginY == doctest::Approx(0.25));

    CHECK(encode(Settings{}) == "{}");
    Settings custom{.scale = 0.75f, .rotation = -0.1f, .marginX = 0.0f, .marginY = 1.0f};
    CHECK(encode(custom) == R"({"scale":0.75,"rotation":-0.1,"marginY":1})");
    CHECK(decode(encode(custom)) == custom);
    Settings odd{.scale = 0.123456789f, .rotation = 1e-7f, .marginX = 0.3f, .marginY = 0.0f};
    CHECK(decode(encode(odd)) == odd);

    // Kotlin's own text, and unknown keys.
    CHECK(decode(R"({"scale":0.6,"rotation":0.0,"marginX":1.0E-5,"marginY":0.2,"new":true})") ==
          Settings{.scale = 0.6f, .rotation = 0.0f, .marginX = 1.0e-5f, .marginY = 0.2f});
    CHECK(decode("{}") == Settings{});
    CHECK_FALSE(decode(R"({"scale":"big"})"));
    CHECK_FALSE(decode(R"({"scale":null})"));
    CHECK_FALSE(decode("[1]"));
    CHECK_FALSE(decode("damaged"));
}

TEST_CASE("Tilt") {
    TiltFilter filter;
    filter.setSensitivity(0.5f);
    // Five measurements of the resting position (the first skipped).
    CHECK_FALSE(filter.onOrientation(9, 9));
    for (int i = 0; i < 4; i++) CHECK_FALSE(filter.onOrientation(0.1f, 0.2f));
    CHECK_FALSE(filter.onOrientation(0, 0)); // the rest is set here
    auto still = filter.onOrientation(0.1f, 0.2f);
    REQUIRE(still);
    CHECK(still->first == 0);
    CHECK(still->second == 0);

    // A big tilt is a full push; pitch is y (inverted), roll is x.
    auto tilted = filter.onOrientation(0.1f - 1.0f, 0.2f + 1.0f);
    REQUIRE(tilted);
    CHECK(tilted->first == 1);
    CHECK(tilted->second == 1);

    // Angles near pi are taken near 0.
    float pi = 3.14159265f;
    auto flipped = filter.onOrientation(0.1f + pi, 0.2f - pi);
    REQUIRE(flipped);
    CHECK(std::abs(flipped->first) < 0.01f);

    filter.reset();
    CHECK_FALSE(filter.onOrientation(0, 0));

    CHECK(tiltCross(0.6f, 0.4f) == std::pair<int, int>{1, 0});
    CHECK(tiltCross(-0.5f, 0.5f) == std::pair<int, int>{0, 0});
    CHECK(tiltCross(0.5f, -0.5f) == std::pair<int, int>{1, 1});
    CHECK(tiltAnalog(0.3f, 0.2f) == std::pair<float, float>{0.3f, -0.2f});
    CHECK(tiltButtons(-0.8f, 0) == std::pair<bool, bool>{true, false});
    CHECK(tiltButtons(0.8f, -1) == std::pair<bool, bool>{false, true});
    CHECK(tiltButtons(0, -0.95f) == std::pair<bool, bool>{true, true});
    CHECK(tiltButtons(0, 0) == std::pair<bool, bool>{false, false});
}
