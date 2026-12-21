// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "cheats/cheats.h"

using namespace lemuroid::cheats;

TEST_CASE(".cht parse and write") {
    std::string text =
        "cheats = 3\r\n\r\n"
        "cheat0_desc = \"Infinite \\\"lives\\\"\"\r\n"
        "cheat0_code = \"00A1B2C3+00000063\"\r\n"
        "cheat0_enable = true\r\n"
        "cheat1_desc = \"Memory search\"\n"
        "cheat1_address = 1234\n"
        "cheat2_code = 7E0DBE09\n"
        "cheat2_lemuroids_custom = true\n"
        "cheat2_lemuroids_pinned = true\n";
    auto cheats = parseCht(text);
    REQUIRE(cheats.size() == 2);
    CHECK(cheats[0] == Cheat{"Infinite \"lives\"", "00A1B2C3+00000063", false, false});
    CHECK(cheats[1] == Cheat{"7E0DBE09", "7E0DBE09", true, true});
    CHECK(parseCht(writeCht(cheats)) == cheats);
    CHECK(writeCht({{"A\nB", "C", true, false}}) ==
          "cheats = 1\n\ncheat0_desc = \"A B\"\ncheat0_code = \"C\"\ncheat0_enable = false\ncheat0_lemuroids_custom = true\n\n");
}

TEST_CASE("Imported files: .cht and mGBA") {
    CHECK(parseImport("\xEF\xBB\xBF  cheat0_code = \"X\"").size() == 1);
    auto mgba = parseImport("!disabled\n# Max money\n0200F3A8:FFFF\n0200F3AC:FF\n\n# \n12345678\nloose\n");
    REQUIRE(mgba.size() == 2);
    CHECK(mgba[0] == Cheat{"Max money", "0200F3A8:FFFF+0200F3AC:FF"});
    CHECK(mgba[1] == Cheat{"12345678+loose", "12345678+loose"});
}

TEST_CASE("Imported files: GameHacking.org XML") {
    auto xml = parseImport(
        "\xEF\xBB\xBF<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<cheats>\n"
        " <!-- <cheat name=\"commented\"><code>1</code></cheat> -->\n"
        " <cheat type=\"cb\" name=\"Battle: 1 Hit Kills\">\n  <code>02023C64 0001</code>\n  <code>32023C64 0001</code>\n </cheat>\n"
        " <cheat type='gs3' name='Tom &amp; Jerry &#233;&#x41;'><code>\n 00000000 18010E3D \n0000243F 00000000</code></cheat>\n"
        " <cheat><name>From element</name><code><![CDATA[A<B]]></code></cheat>\n"
        " <cheat name=\"No code\"></cheat>\n"
        " <cheat><code>C1</code><codes/></cheat>\n"
        "</cheats>\n");
    REQUIRE(xml.size() == 4);
    CHECK(xml[0] == Cheat{"Battle: 1 Hit Kills", "02023C64 0001+32023C64 0001"});
    CHECK(xml[1] == Cheat{"Tom & Jerry \xC3\xA9" "A", "00000000 18010E3D+0000243F 00000000"});
    CHECK(xml[2] == Cheat{"From element", "A<B"});
    CHECK(xml[3] == Cheat{"C1", "C1"});
    // Broken files give what can be read, never crash.
    CHECK(parseImport("<cheats><cheat name=\"x\"><code>1").empty());
    CHECK(parseImport("<cheat name=\"&#xFFFFFFFFFF;&#55296;&;\"><code>1</code></cheat>")[0].description == "&#xFFFFFFFFFF;&#55296;&;");
}

TEST_CASE("Only valid codes are imported") {
    // Every format of RetroArch's database.
    for (const char* code : {"02023C64 0001", "0200F3A8:FFFF", "7E0DBE09", "DD62-6DAD", "SXIOPO", "AEKPGZAA",
                             "ABCD-EFGH", "00A-17B-C49", "8009C6E4 03E7", "D00EBE53 0000;800EBE53 03E7",
                             "_L 0x20123456 0x00000063", "7E1EBA??", "FF1295:XX", "**65-4FAD", "$0D2A2D96",
                             "FFE01F:000?+FF8747:00??"}) {
        CHECK_MESSAGE(isValidCode(code), std::string(code));
    }
    for (const char* code : {"", "Hello world", "N/A", "idkfa", "<html>", "02023C64 0001+Hello", "80899999999999999475712.00",
                             "\"02023C64", "02023C64 0001 (Streets of Rage)"}) {
        CHECK_MESSAGE(!isValidCode(code), std::string(code));
    }
    CHECK(!isValidCode(std::string(MAX_CODE_LINE_LENGTH + 1, 'A')));
    std::string many;
    for (size_t i = 0; i <= MAX_CODE_LINES; i++) many += "00000000+";
    CHECK(!isValidCode(many));

    auto mixed = importCheats("# Good\n02023C64 0001\n# Text\nJust some words here\n# Also good\nSXIOPO\n");
    REQUIRE(mixed.cheats.size() == 2);
    CHECK(mixed.skipped == 1);
    CHECK(mixed.cheats[1].description == "Also good");
    CHECK(importCheats("Dear diary, today I played games.\nIt was fun.").cheats.empty());
    CHECK(importCheats("<html><body>Not cheats</body></html>").cheats.empty());
    CHECK(importCheats(std::string("# Binary\n0000\0\x01\x02", 14)).cheats.empty());
    CHECK(importCheats("cheats = 1\ncheat0_desc = \"A\\tB\"\ncheat0_code = \"7E0DBE09\"").cheats.size() == 1);

    CHECK(cleanDescription(" A\tB\x01 ") == "A B");
    CHECK(cleanDescription(std::string(300, 'a')).size() == MAX_DESCRIPTION_LENGTH);
    std::string accents;
    for (int i = 0; i < 150; i++) accents += "\xC3\xA9"; // 300 bytes of "é"
    CHECK(cleanDescription(accents).size() == MAX_DESCRIPTION_LENGTH); // cut between characters
}

TEST_CASE("Code lines") {
    CHECK(codeFromLines(" A \r\n\nB\rC ") == "A+B+C");
    CHECK(codeLines("A + B++") == std::vector<std::string>{"A", "B"});
    CHECK(normalizedCode("ab 12") == "AB12");
    CHECK(chtFileName(" Zelda: A Link? ") == "Zelda_ A Link_.cht");
}

TEST_CASE("Merging, importing and restoring") {
    auto merged = mergeDownloaded({{{"a", "x1"}, {"b", "x2"}}, {{"c", "X 1", true}, {"d", "x3", true}}});
    REQUIRE(merged.size() == 3);
    CHECK(merged[2] == Cheat{"d", "x3", false, false});

    int added = 0;
    auto withImported = addImported({{"a", "x1"}}, {{"dup", "X1"}, {"new", "y"}, {"new2", "y"}}, added);
    CHECK(added == 1);
    CHECK(withImported.back() == Cheat{"new", "y", true, false});

    std::vector<Cheat> current = {{"mine", "m", true}, {"old", "o"}, {"b", "x2", false, true}};
    int restored = 0;
    auto result = restoreDatabase(current, {{"a", "x1"}, {"b", "x2"}}, restored);
    CHECK(restored == 1);
    REQUIRE(result.size() == 4);
    CHECK(result[0].description == "mine");
    CHECK(result[1].description == "a");
    CHECK((result[2].description == "b" && result[2].pinned));
    CHECK(result[3].description == "old");
}

TEST_CASE("Cheat index matching") {
    Index index("#Nintendo - Game Boy Advance\nPokemon - Emerald Version (USA, Europe)\nPokemon - Emerald Version (Japan)\n"
                "Pokemon - Emerald Version (World) (Action Replay)\nOther (USA)\n#Sega - Mega Drive - Genesis\nSonic (World)\n");
    CHECK(index.match("Nintendo - Game Boy Advance", "Other (USA)") == std::vector<std::string>{"Other (USA)"});
    CHECK(index.match("Nintendo - Game Boy Advance", "Pokemon - Emerald Version (USA)") ==
          std::vector<std::string>{"Pokemon - Emerald Version (USA, Europe)"});
    CHECK(index.match("Nintendo - Game Boy Advance", "Pokemon - Emerald Version (Korea)") ==
          std::vector<std::string>{"Pokemon - Emerald Version (World) (Action Replay)"});
    CHECK(index.match("Nintendo - Game Boy Advance", "Pokémon & Co").empty());
    CHECK(index.match("Unknown", "Sonic (World)").empty());
}

TEST_CASE("FBNeo cheats") {
    auto options = fbneo::parseOptions({
        {"fbneo-cheat-10-x", "[Cheat][Lives] Infinite lives; 1 - Enabled|0 - Disabled"},
        {"fbneo-cheat-2-y", "Select level; 0 - Disabled|2 - Level 2|1 - Level 1"},
        {"fbneo-cheat-3-z", "Broken; 0 - Disabled"},
        {"fbneo-dipswitch", "x; 0 - a|1 - b"},
    });
    REQUIRE(options.size() == 2);
    CHECK(options[0].name == "Select level");
    CHECK(options[0].values == std::vector<std::string>{"0 - Disabled", "1 - Level 1", "2 - Level 2"});
    CHECK(options[1].name == "Infinite lives");
    CHECK(options[1].values[0] == "0 - Disabled");
    CHECK(fbneo::label("1 - Level 1") == "Level 1");
    CHECK(fbneo::includes("; x\n  INCLUDE \"sf2\"\ninclude \"\"\ncheat \"Lives\"") == std::vector<std::string>{"sf2"});
    CHECK(fbneo::looksLikeCheatFile("<html>\n Cheat \"x\""));
    CHECK(!fbneo::looksLikeCheatFile("<html>cheat \"x\""));
    CHECK(fbneo::romset("sf2ce.zip") == "sf2ce");
    CHECK(fbneo::romset("bad name.zip").empty());
    CHECK(fbneo::archiveEntryName("FBNeo-cheats-master/cheats/sf2.ini") == "sf2");
    CHECK(fbneo::archiveEntryName("FBNeo-cheats-master/README.ini").empty());
}

TEST_CASE("Cheats XML import: attributes and CDATA") {
    using lemuroid::cheats::parseImport;
    // "name" inside another attribute's value is not the name.
    auto cheats = parseImport(R"(<cheats><cheat desc="x name='wrong'" name="Right"><code>7E0DBE:FF</code></cheat></cheats>)");
    REQUIRE(cheats.size() == 1);
    CHECK(cheats[0].description == "Right");
    // Attributes with single quotes, spaces around '=' and no name at all.
    cheats = parseImport("<cheats><cheat type='cb' name = 'Spaced'><code>7E0DBE:FF</code></cheat>"
                         "<cheat type=\"x\"><code>7E0DBF:01</code></cheat></cheats>");
    REQUIRE(cheats.size() == 2);
    CHECK(cheats[0].description == "Spaced");
    CHECK(cheats[1].description == "7E0DBF:01");
    // "<!--" inside CDATA is text; a real comment is still skipped.
    cheats = parseImport("<cheats><!-- <cheat name=\"Hidden\"><code>00</code></cheat> -->"
                         "<cheat><name><![CDATA[A <!-- B]]></name><code>7E0DBE:FF</code></cheat></cheats>");
    REQUIRE(cheats.size() == 1);
    CHECK(cheats[0].description == "A <!-- B");
}

TEST_CASE("Cheats split for cores with fixed buffers") {
    using lemuroid::cheats::codesForCore;
    // Cores without a limit get the codes as they are; empty ones are left out.
    CHECK(codesForCore("MGBA", {"A B+C D", "", "  "}) == std::vector<std::string>{"A B+C D"});

    // snes9x: 255 bytes, split between lines only.
    std::vector<std::string> lines;
    std::string code;
    for (int i = 0; i < 40; i++) {
        auto line = "7E" + std::to_string(1000 + i) + ":01";
        lines.push_back(line);
        code += (i ? "+" : "") + line;
    }
    auto pieces = codesForCore("SNES9X", {code});
    REQUIRE(pieces.size() > 1);
    std::string rejoined;
    for (const auto& piece : pieces) {
        CHECK(piece.size() <= 255);
        rejoined += (rejoined.empty() ? "" : "+") + piece;
    }
    CHECK(rejoined == code);
    CHECK(codesForCore("SNES9X", {"7E0000:01"}) == std::vector<std::string>{"7E0000:01"});
    // A line too long for the core on its own is left out, the rest kept.
    CHECK(codesForCore("PICODRIVE", {std::string(300, 'A') + "+FF0000:0001"}) ==
          std::vector<std::string>{"FF0000:0001"});

    // Mupen64Plus: at most 254 numbers, never cut after a conditional line.
    std::string n64;
    for (int i = 0; i < 126; i++) n64 += "8100000" + std::to_string(i % 10) + " 0001+";
    n64 += "D0000000 0001+81000000 0002+D0000001 0003+81000001 0004";
    auto n64Pieces = codesForCore("MUPEN64_PLUS_NEXT", {n64});
    REQUIRE(n64Pieces.size() == 2);
    // 252 numbers, then the conditional that would be cut from its line moves with it.
    CHECK(n64Pieces[0].find('D') == std::string::npos);
    CHECK(n64Pieces[1] == "D0000000 0001+81000000 0002+D0000001 0003+81000001 0004");

    // A chain too long for the core goes with the line it works on.
    std::string chain;
    for (int i = 0; i < 130; i++) chain += "D0000000 0001+";
    CHECK(codesForCore("MUPEN64_PLUS_NEXT", {chain + "81000000 0002+81000004 0003"}) ==
          std::vector<std::string>{"81000004 0003"});

    // Only N64 GameShark lines starting with D or 50 work on the next line: a long SNES Game Genie
    // cheat made of "DD..." codes is split like any other, nothing left out.
    std::string genie;
    for (int i = 0; i < 30; i++) genie += (i ? "+" : "") + std::string("DD62-3B1") + char('A' + i % 6);
    auto geniePieces = codesForCore("SNES9X", {genie});
    std::string genieRejoined;
    for (const auto& piece : geniePieces) genieRejoined += (genieRejoined.empty() ? "" : "+") + piece;
    CHECK(genieRejoined == genie);

    // A line too long for the core takes its condition with it, so the condition can't end up on
    // the next line; a too-long condition takes the line it works on.
    std::string tooLong;
    for (int i = 0; i < 300; i++) tooLong += "81 ";
    CHECK(codesForCore("MUPEN64_PLUS_NEXT", {"D0000000 0001+" + tooLong + "+81000000 0002"}) ==
          std::vector<std::string>{"81000000 0002"});
    CHECK(codesForCore("MUPEN64_PLUS_NEXT", {"D0 " + tooLong + "+81000000 0002+81000004 0003"}) ==
          std::vector<std::string>{"81000004 0003"});
}
