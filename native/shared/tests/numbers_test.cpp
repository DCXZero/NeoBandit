// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "util/json.h"
#include "util/jsonreader.h"
#include "util/numbers.h"

#include <clocale>
#include <string>

using namespace lemuroid;

namespace {

void checkNumbers() {
    CHECK(numbers::format(0.5, 9) == "0.5");
    CHECK(numbers::shortestFloat(0.1f) == "0.1");
    CHECK(numbers::shortestFloat(1.0f / 3.0f) == "0.33333334");
    CHECK(numbers::parseDouble("2.25") == 2.25);
    CHECK(numbers::parseFloat("-0.75") == -0.75f);
    CHECK(json::parse("{\"a\":1.5}")->member("a")->asDouble() == 1.5);
}

} // namespace

TEST_CASE("Numbers use '.' in any C locale") {
    checkNumbers();
    std::string previous = std::setlocale(LC_NUMERIC, nullptr);
    const char* comma[] = {"de_DE.UTF-8", "de_DE.utf8", "de_DE", "German_Germany.1252"};
    bool switched = false;
    for (const char* name : comma) {
        if (std::setlocale(LC_NUMERIC, name) != nullptr) { switched = true; break; }
    }
    if (switched) checkNumbers();
    else MESSAGE("no locale with a ',' decimal point here; only the \"C\" locale was checked");
    std::setlocale(LC_NUMERIC, previous.c_str());
}
