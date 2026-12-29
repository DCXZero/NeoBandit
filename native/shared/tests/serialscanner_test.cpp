// SPDX-License-Identifier: GPL-3.0-or-later

#include "doctest.h"
#include "scanner/serialscanner.h"

#include <cstring>
#include <vector>

using namespace lemuroid::scanner;

namespace {

void put(std::vector<uint8_t>& data, size_t offset, const char* text) {
    std::memcpy(data.data() + offset, text, std::strlen(text));
}

}

TEST_CASE("unknown formats have nothing to read") {
    CHECK(bytesNeeded("game.gba") == 0);
    CHECK(bytesNeeded("noextension") == 0);
    std::vector<uint8_t> data(100, 0);
    auto info = extractInfo("game.gba", data.data(), data.size());
    CHECK_FALSE(info.serial.has_value());
    CHECK_FALSE(info.systemId.has_value());
}

TEST_CASE("bytes needed cover the whole search") {
    CHECK(bytesNeeded("GAME.BIN") == 73632);
    CHECK(bytesNeeded("game.pbp") == 2102272);
    CHECK(bytesNeeded("game.3ds") == 0x1150 + 10);
    CHECK(bytesNeeded("game.cci") == 0x1150 + 10);
}

TEST_CASE("PlayStation serial") {
    std::vector<uint8_t> data(80000, 0);
    put(data, 0x9320, "PLAYSTATION");
    put(data, 40000, "SLUS_005.94;1");
    auto info = extractInfo("game.bin", data.data(), data.size());
    CHECK(info.systemId == "psx");
    CHECK(info.serial == "SLUS-00594");
}

TEST_CASE("PlayStation disc too short for a serial") {
    std::vector<uint8_t> data(0x9400, 0);
    put(data, 0x9320, "PLAYSTATION");
    auto info = extractInfo("game.bin", data.data(), data.size());
    CHECK_FALSE(info.systemId.has_value());
    CHECK_FALSE(info.serial.has_value());
}

TEST_CASE("PlayStation disc without a serial keeps the system") {
    std::vector<uint8_t> data(70000, 0);
    put(data, 0x8008, "PLAYSTATION");
    auto info = extractInfo("game.iso", data.data(), data.size());
    CHECK(info.systemId == "psx");
    CHECK_FALSE(info.serial.has_value());
}

TEST_CASE("serial across two search windows is found") {
    std::vector<uint8_t> data(80000, 0);
    put(data, 0x8008, "PSP GAME");
    put(data, 8185, "ULUS-10041|");
    auto info = extractInfo("game.iso", data.data(), data.size());
    CHECK(info.systemId == "psp");
    CHECK(info.serial == "ULUS-10041");
}

TEST_CASE("Sega CD serial and region") {
    std::vector<uint8_t> data(0x400, ' ');
    put(data, 0x10, "SEGADISCSYSTEM");
    put(data, 0x193, "MK-4407 -00     ");
    put(data, 0x200, "U");
    auto info = extractInfo("game.bin", data.data(), data.size());
    CHECK(info.systemId == "scd");
    CHECK(info.serial == "MK-4407");

    put(data, 0x200, "E");
    info = extractInfo("game.bin", data.data(), data.size());
    CHECK(info.serial == "MK-4407-50");
}

TEST_CASE("Dreamcast track, with whole sectors or only their data") {
    for (const size_t offset : {size_t(0), size_t(16)}) {
        std::vector<uint8_t> data(64 * 1024);
        put(data, offset, "SEGA SEGAKATANA SEGA ENTERPRISES");
        CHECK(isDreamcastTrack(data.data(), data.size()));
        CHECK(!isDreamcastTrack(data.data(), offset + 10));
        // Alone it isn't a game.
        CHECK(!extractInfo("track03.bin", data.data(), data.size()).systemId);
    }
}

TEST_CASE("small Atari bin is not a disc") {
    std::vector<uint8_t> data(4096, 0xFF);
    auto info = extractInfo("game.bin", data.data(), data.size());
    CHECK_FALSE(info.systemId.has_value());
}

TEST_CASE("3DS serial") {
    std::vector<uint8_t> data(0x1200, 0);
    put(data, 0x1150, "CTR-P-ABCE");
    auto info = extractInfo("game.3ds", data.data(), data.size());
    CHECK(info.systemId == "3ds");
    CHECK(info.serial == "CTR-P-ABCE");

    std::vector<uint8_t> tiny(16, 0);
    info = extractInfo("game.3ds", tiny.data(), tiny.size());
    CHECK(info.serial == "");
}

TEST_CASE("PBP picks the system from the serial") {
    std::vector<uint8_t> data(2102272, 0);
    put(data, 1000000, "SCES-01237  ");
    auto info = extractInfo("game.PBP", data.data(), data.size());
    CHECK(info.systemId == "psx");
    CHECK(info.serial == "SCES-01237");

    std::vector<uint8_t> small(1000, 0);
    info = extractInfo("game.pbp", small.data(), small.size());
    CHECK_FALSE(info.serial.has_value());
}

TEST_CASE("Zip game entry and CRC rules") {
    CHECK(isGameEntry(95, 100));
    CHECK(!isGameEntry(90, 100));
    CHECK(!isGameEntry(0, 100));
    CHECK(!isGameEntry(95, -1));
    CHECK(needsCrc(999'999'999LL, false));
    CHECK(!needsCrc(1'000'000'000LL, false));
    CHECK(!needsCrc(10, true));
}
