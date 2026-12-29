// SPDX-License-Identifier: GPL-3.0-or-later
#include <algorithm>
#include <cmath>

#include "doctest.h"
#include "loading/loading.h"

using namespace lemuroid;

TEST_CASE("loading: it never jumps, and the light stays in the bar") {
    auto last = loading::at(0);
    float least = 1, most = 0, shortest = 1, longest = 0;
    for (int i = 1; i < 20000; i++) {
        const auto now = loading::at(i / 1000.0);
        REQUIRE(now.left >= 0);
        REQUIRE(now.right <= 1);
        REQUIRE(now.right - now.left > 0.08f);
        REQUIRE(std::abs(now.left - last.left) < 0.02f);
        REQUIRE(std::abs(now.right - last.right) < 0.02f);
        REQUIRE(std::abs(now.turn - last.turn) < 0.1f);
        REQUIRE(std::abs(now.eyesX - last.eyesX) < 0.001f);
        least = std::min(least, now.left);
        most = std::max(most, now.right);
        shortest = std::min(shortest, now.right - now.left);
        longest = std::max(longest, now.right - now.left);
        last = now;
    }
    CHECK(least < 0.01f);
    CHECK(most > 0.99f);
    CHECK(shortest < 0.15f);
    CHECK(longest > 0.55f);
    // Days later, too.
    CHECK(loading::at(1e6).eyesOpen > 0);
}
