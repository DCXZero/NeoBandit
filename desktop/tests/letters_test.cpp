// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "doctest.h"

#include <QFile>

#include "bigscreen/letters.h"

using namespace bigscreen;

TEST_CASE("letters: pasted in one line") {
    CHECK(lettersIn("Pokémon 日本") == 10);
    CHECK(inOneLine("82025840 0000\r\n\r\n  82025842\t0001 \n", '+', 100) == "82025840 0000+82025842 0001");
    CHECK(inOneLine("Zelda", ' ', 100) == "Zelda");
    CHECK(inOneLine("日本語", ' ', 2) == "日本");
    CHECK(inOneLine("one\ntwo", '+', 4) == "one");
    CHECK(inOneLine("a\x01\x7f" "b", ' ', 9) == "ab");
    CHECK(inOneLine(" \n\t", '+', 9).empty());
    CHECK(inOneLine("a", ' ', 0).empty());
}

TEST_CASE("letters: right to left") {
    CHECK_FALSE(hasRightToLeft("Chrono Trigger é 日本"));
    CHECK(hasRightToLeft("לחץ"));
    CHECK(isRightToLeft("1. שלום A"));
    CHECK_FALSE(isRightToLeft("NeoBandit שלום"));
    CHECK(drawingOrder("Play 1") == "Play 1");
    CHECK(drawingOrder("אבג") == "גבא");
    CHECK(drawingOrder("אב (גד) 12.5%") == "12.5% (דג) בא");
    CHECK(drawingOrder("אב NeoBandit 2, גד.") == ".דג ,NeoBandit 2 בא");
    CHECK(drawingOrder("Sonic אב 3 x") == "Sonic 3 בא x");
    // What's between brackets, at the end of a text from the left.
    CHECK(drawingOrder("Tetris (אב)") == "Tetris (בא)");
}

TEST_CASE("letters: Arabic's join") {
    // Alone, first, middle and last; the ones that don't join the next; lam and alef; without the marks.
    CHECK(joined("6:37\u202fπ.μ.") == "6:37 π.μ.");
    CHECK(joined("ب") == "\ufe8f");
    CHECK(joined("ببب") == "\ufe91\ufe92\ufe90");
    CHECK(joined("دار") == "\ufea9\ufe8d\ufead");
    CHECK(joined("سلام") == "\ufeb3\ufefc\ufee1");
    CHECK(joined("بً ب") == "\ufe8f \ufe8f");
    CHECK(joined("Tetris") == "Tetris");
}

TEST_CASE("letters: lines") {
    const auto lines = [](const std::string& text, float wide) {
        std::vector<std::string> all;
        for (size_t at = 0; at < text.size();) {
            size_t next = at;
            const size_t end = lineEnd(text, at, wide, [](char32_t) { return 1.0f; }, next);
            REQUIRE(next > at);
            all.push_back(text.substr(at, end - at));
            at = next;
        }
        return all;
    };
    using Lines = std::vector<std::string>;
    CHECK(lines("one two three", 7) == Lines {"one two", "three"});
    CHECK(lines("one  two", 4) == Lines {"one", "two"});
    CHECK(lines("one\n\ntwo", 9) == Lines {"one", "", "two"});
    CHECK(lines("wonderful", 4) == Lines {"wond", "erfu", "l"});
    CHECK(lines("ab", 0.5f) == Lines {"a", "b"});
    CHECK(lines("DS の本体を選ぶ。", 6) == Lines {"DS の本体", "を選ぶ。"});
    CHECK(lines("あいう。え", 3) == Lines {"あい", "う。え"});
}
