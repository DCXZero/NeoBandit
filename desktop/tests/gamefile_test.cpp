// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
// Which system a file that was opened is for.
#include "doctest.h"

#include <filesystem>
#include <fstream>

#include <QTemporaryDir>

#include "gamefile.h"

namespace {

void write(const std::filesystem::path& file, const std::string& bytes) { std::ofstream(file, std::ios::binary) << bytes; }

} // namespace

TEST_CASE("A .cue is for the system that its tracks say") {
    const QTemporaryDir temporary;
    const auto folder = std::filesystem::path(temporary.path().toStdString());
    const app::DataFolder data((folder / "data").string(), (folder / "local").string());
    // The first ones of a Dreamcast disc don't say it.
    std::string first(0x10000, '\0'), third = first, mega = first;
    third.replace(0x10, 15, "SEGA SEGAKATANA");
    mega.replace(0x10, 14, "SEGADISCSYSTEM");
    write(folder / "1.bin", first);
    write(folder / "3.bin", third);
    write(folder / "mega.bin", mega);
    write(folder / "dc.cue", "FILE \"1.bin\" BINARY\n  TRACK 01 MODE1/2352\nFILE \"2.bin\" BINARY\n  TRACK 02 AUDIO\nFILE \"3.bin\" BINARY\n");
    write(folder / "mega.cue", "FILE \"mega.bin\" BINARY\n");
    write(folder / "other.cue", "FILE \"1.bin\" BINARY\n");

    bool asked = false, hasDreamcast = false;
    const auto systemOf = [&](const char* name) -> std::string {
        const auto game = app::openGameFile((folder / name).string(), data, [&](const std::string&, const auto& systems) {
            asked = true;
            for (const auto* system : systems) if (system->dbName == "dreamcast") hasDreamcast = true;
            return nullptr;
        });
        return game ? game->system->dbName : std::string();
    };
    CHECK(systemOf("dc.cue") == "dreamcast");
    CHECK(systemOf("mega.cue") == "scd");
    CHECK_FALSE(asked);
    CHECK(systemOf("other.cue").empty());
    CHECK(hasDreamcast);
}
