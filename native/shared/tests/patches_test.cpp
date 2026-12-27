// SPDX-License-Identifier: GPL-3.0-or-later
#include "doctest.h"

#include <random>
#include <string>

#include "library/patches.h"
#include "util/files.h"

using namespace lemuroid::patches;
using Bytes = std::vector<uint8_t>;

namespace {

void number(Bytes& patch, uint64_t value) {
    while (true) {
        const auto part = uint8_t(value & 0x7F);
        value >>= 7;
        if (value == 0) { patch.push_back(part | 0x80); return; }
        patch.push_back(part);
        value--;
    }
}

void crc(Bytes& patch, const Bytes& of) {
    const auto value = lemuroid::files::crc32(0, of.data(), of.size());
    for (int i = 0; i < 4; i++) patch.push_back(uint8_t(value >> (8 * i)));
}

Bytes text(const std::string& value) { return {value.begin(), value.end()}; }

void append(Bytes& to, const Bytes& what) { to.insert(to.end(), what.begin(), what.end()); }

Bytes numbered(size_t size) {
    Bytes data(size);
    for (size_t i = 0; i < size; i++) data[i] = uint8_t(i * 7 + i / 256);
    return data;
}

void footer(Bytes& patch, const Bytes& game, const Bytes& result) {
    crc(patch, game);
    crc(patch, result);
    crc(patch, Bytes(patch));
}

/** Every kind of copy: "ABCDEFGH" to "ABxyzEFGABABAB". */
Bytes bps(const Bytes& game, const Bytes& result) {
    auto patch = text("BPS1");
    number(patch, game.size());
    number(patch, result.size());
    number(patch, 4);
    append(patch, text("note"));
    number(patch, (2 - 1) << 2 | 0); // AB, from the same place
    number(patch, (3 - 1) << 2 | 1); // xyz
    append(patch, text("xyz"));
    number(patch, (3 - 1) << 2 | 2); // EFG, from the game at 4
    number(patch, 4 << 1);
    number(patch, (2 - 1) << 2 | 2); // AB, from the game: back 7
    number(patch, 7 << 1 | 1);
    number(patch, (4 - 1) << 2 | 3); // ABAB, from the result at 8, where it is being written
    number(patch, 8 << 1);
    footer(patch, game, result);
    return patch;
}

Bytes ups(const Bytes& game, const Bytes& result) {
    auto patch = text("UPS1");
    number(patch, game.size());
    number(patch, result.size());
    const auto most = std::max(game.size(), result.size());
    const auto change = [&](size_t i) { return uint8_t((i < game.size() ? game[i] : 0) ^ (i < result.size() ? result[i] : 0)); };
    size_t last = 0;
    for (size_t i = 0; i < most; i++) {
        if (change(i) == 0) continue;
        number(patch, i - last);
        while (i < most && change(i) != 0) patch.push_back(change(i++));
        patch.push_back(0);
        last = i + 1;
    }
    footer(patch, game, result);
    return patch;
}

} // namespace

TEST_CASE("A patch has the game's name") {
    CHECK(patchNames("My game (USA).v1.sfc").front() == "My game (USA).v1.bps");
    CHECK(patchNames("game.nes")[2] == "game.ips");
    CHECK(canPatch("game.sfc"));
    CHECK(canPatch("disc.iso"));
    CHECK_FALSE(canPatch("kof98.zip"));
    CHECK_FALSE(canPatch("disc.CUE"));
    CHECK_FALSE(canPatch("no extension"));
}

TEST_CASE("BPS: every kind of copy, and what it says of its game") {
    const auto game = text("ABCDEFGH"), result = text("ABxyzEFGABABAB");
    const auto patch = bps(game, result);
    auto played = game;
    CHECK(applyPatch(played, patch) == Result::Applied);
    CHECK(played == result);
    CHECK(applyPatch(played, patch) == Result::AlreadyApplied);
    auto other = text("ABCDEFGX");
    CHECK(applyPatch(other, patch) == Result::WrongGame);
    CHECK(other == text("ABCDEFGX"));
    for (size_t i = 0; i < patch.size(); i++) {
        auto damaged = patch;
        damaged[i] ^= 0x10;
        auto same = game;
        CHECK(applyPatch(same, damaged) == Result::Damaged);
        CHECK(same == game);
        damaged = Bytes(patch.begin(), patch.begin() + ptrdiff_t(i));
        CHECK(applyPatch(same, damaged) == Result::Damaged);
    }
}

TEST_CASE("UPS: longer and shorter games") {
    for (const size_t size : {1000u, 1500u, 700u}) {
        const auto game = numbered(1000);
        auto result = game;
        result.resize(size, 0x55);
        result[0] = uint8_t(result[0] + 1);
        for (size_t i = 100; i < 140; i++) result[i] = 9;
        result[size - 1] = uint8_t(result[size - 1] + 1);
        auto played = game;
        CHECK(applyPatch(played, ups(game, result)) == Result::Applied);
        CHECK(played == result);
    }
}

TEST_CASE("BPS and UPS find a SNES game with a copier's header, and N64 games in other orders") {
    const auto plain = numbered(4096);
    auto result = plain;
    result[5] = 1;
    auto headered = Bytes(512, 0xEE);
    append(headered, plain);
    CHECK(applyPatch(headered, ups(plain, result)) == Result::Applied);
    CHECK(headered == result);

    Bytes cartridge = {0x80, 0x37, 0x12, 0x40, 1, 2, 3, 4};
    const Bytes patched = {0x80, 0x37, 0x12, 0x40, 1, 2, 3, 9};
    Bytes byPairs = {0x37, 0x80, 0x40, 0x12, 2, 1, 4, 3}, byFours = {0x40, 0x12, 0x37, 0x80, 4, 3, 2, 1};
    for (auto* game : {&cartridge, &byPairs, &byFours}) {
        CHECK(applyPatch(*game, ups({0x80, 0x37, 0x12, 0x40, 1, 2, 3, 4}, patched)) == Result::Applied);
        CHECK(*game == patched);
    }
}

TEST_CASE("IPS: changes, runs, a longer game and a cut") {
    auto patch = text("PATCH");
    append(patch, {0, 0, 2, 0, 3, 'x', 'y', 'z'});
    append(patch, {0, 0, 10, 0, 0, 0, 4, 'r'});
    append(patch, text("EOF"));
    auto game = text("ABCDEFGH");
    CHECK(applyPatch(game, patch) == Result::Applied);
    CHECK(game == Bytes {'A', 'B', 'x', 'y', 'z', 'F', 'G', 'H', 0, 0, 'r', 'r', 'r', 'r'});
    append(patch, {0, 0, 6});
    game = text("ABCDEFGH");
    CHECK(applyPatch(game, patch) == Result::Applied);
    CHECK(game == text("ABxyzF"));

    game = text("ABCDEFGH");
    for (size_t i = 0; i < patch.size() - 3; i++) {
        CHECK(applyPatch(game, Bytes(patch.begin(), patch.begin() + ptrdiff_t(i))) == Result::Damaged);
        CHECK(game == text("ABCDEFGH"));
    }
    CHECK(applyPatch(game, text("Not a patch")) == Result::Damaged);
}

TEST_CASE("IPS: a change at the place that spells EOF") {
    Bytes game(0x454F46 + 1, 1);
    auto patch = text("PATCHEOF");
    append(patch, {0, 1, 7});
    append(patch, text("EOF"));
    CHECK(applyPatch(game, patch) == Result::Applied);
    CHECK(game.back() == 7);
}

TEST_CASE("Patches of nonsense never read or write outside") {
    std::mt19937 random(1);
    for (int i = 0; i < 20000; i++) {
        auto patch = text(i % 3 == 0 ? "BPS1" : i % 3 == 1 ? "UPS1" : "PATCH");
        const auto game = numbered(random() % 200);
        if (i % 3 != 2) {
            number(patch, game.size());
            number(patch, random() % 300);
        }
        for (auto left = random() % 80; left > 0; left--) patch.push_back(uint8_t(random()));
        if (i % 3 != 2) footer(patch, game, numbered(10));
        auto played = game;
        if (applyPatch(played, patch) == Result::Damaged) CHECK(played == game);
    }
}
