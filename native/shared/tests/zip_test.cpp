// SPDX-License-Identifier: GPL-3.0-or-later
#include "doctest.h"

#include <zlib.h>

#include <filesystem>
#include <fstream>
#include <iterator>

#include "util/files.h"
#include "util/zip.h"

using namespace lemuroid;

namespace {

void put(std::string& out, uint64_t value, int bytes) {
    for (int i = 0; i < bytes; i++) out += char(value >> (8 * i));
}

std::string deflated(const std::string& data) {
    std::string out(data.size() + 100, '\0');
    z_stream stream {};
    deflateInit2(&stream, 9, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(data.data()));
    stream.avail_in = uInt(data.size());
    stream.next_out = reinterpret_cast<Bytef*>(out.data());
    stream.avail_out = uInt(out.size());
    deflate(&stream, Z_FINISH);
    out.resize(stream.total_out);
    deflateEnd(&stream);
    return out;
}

/** A zip with one stored and one deflated entry. */
std::string makeZip(const std::string& first, const std::string& second) {
    std::string zip, directory;
    auto add = [&](const std::string& name, const std::string& data, bool compress) {
        const std::string packed = compress ? deflated(data) : data;
        const uint32_t crc = files::crc32(0, reinterpret_cast<const uint8_t*>(data.data()), data.size());
        const auto offset = zip.size();
        std::string common;
        put(common, 20, 2); put(common, 0, 2); put(common, compress ? 8 : 0, 2); put(common, 0, 4);
        put(common, crc, 4); put(common, packed.size(), 4); put(common, data.size(), 4);
        put(common, name.size(), 2); put(common, 0, 2);
        put(zip, 0x04034b50, 4);
        zip += common + name + packed;
        put(directory, 0x02014b50, 4); put(directory, 20, 2);
        directory += common;
        put(directory, 0, 2); put(directory, 0, 2); put(directory, 0, 2); put(directory, 0, 4); put(directory, offset, 4);
        directory += name;
    };
    add("readme.txt", first, false);
    add("Game (Europe).nes", second, true);
    const auto start = zip.size();
    zip += directory;
    put(zip, 0x06054b50, 4); put(zip, 0, 4); put(zip, 2, 2); put(zip, 2, 2);
    put(zip, directory.size(), 4); put(zip, start, 4); put(zip, 7, 2);
    return zip + "comment";
}

struct Folder {
    std::filesystem::path path = std::filesystem::temp_directory_path() / "lemuroid-zip-test-\u00e9";
    Folder() { std::filesystem::create_directories(path); }
    ~Folder() { std::filesystem::remove_all(path); }
    std::string file(const std::string& name) const {
        const auto text = (path / name).u8string();
        return {text.begin(), text.end()};
    }
};

void write(const std::string& path, const std::string& data) {
    std::ofstream(files::pathOf(path), std::ios::binary) << data;
}

std::string read(const std::string& path) {
    std::ifstream file(files::pathOf(path), std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

} // namespace

TEST_CASE("zip: lists and extracts stored and deflated entries") {
    Folder folder;
    std::string game;
    for (int i = 0; i < 400000; i++) game += char(int64_t(i) * i >> 7);
    const auto path = folder.file("a.zip");
    write(path, makeZip("hello", game));
    const auto entries = zip::list(path);
    REQUIRE(entries);
    REQUIRE(entries->size() == 2);
    CHECK(entries->at(1).name == "Game (Europe).nes");
    CHECK(entries->at(1).size == game.size());
    CHECK(zip::extract(path, entries->at(0), folder.file("0")));
    CHECK(read(folder.file("0")) == "hello");
    CHECK(zip::extract(path, entries->at(1), folder.file("1")));
    // Only the beginning.
    CHECK(zip::start(path, entries->at(0), 3).size() == 3);
    CHECK(zip::start(path, entries->at(1), 1 << 20).size() == entries->at(1).size);
    CHECK(read(folder.file("1")) == game);

    // More contents than announced, or other ones: refused, and no file is left.
    auto wrong = entries->at(1);
    wrong.size = 10;
    CHECK_FALSE(zip::extract(path, wrong, folder.file("2")));
    CHECK_FALSE(files::exists(folder.file("2")));
    wrong = entries->at(1);
    wrong.crc ^= 1;
    CHECK_FALSE(zip::extract(path, wrong, folder.file("2")));
}

TEST_CASE("zip: damaged files are refused, never read past their end") {
    Folder folder;
    const auto path = folder.file("b.zip");
    CHECK_FALSE(zip::list(folder.file("missing.zip")));
    write(path, "PK");
    CHECK_FALSE(zip::list(path));
    const auto whole = makeZip("hello", std::string(3000, 'x') + "end");
    for (size_t cut = 0; cut < whole.size(); cut += 7) {
        write(path, whole.substr(0, cut));
        if (const auto entries = zip::list(path)) for (const auto& entry : *entries) zip::extract(path, entry, folder.file("c"));
    }
    for (size_t at = 0; at < whole.size(); at++) {
        auto changed = whole;
        changed[at] = char(changed[at] ^ 0xFF);
        write(path, changed);
        if (const auto entries = zip::list(path)) for (const auto& entry : *entries) zip::extract(path, entry, folder.file("c"));
    }
}
