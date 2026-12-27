// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "patches.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <string_view>
#include <utility>

#include "util/files.h"

namespace lemuroid::patches {

namespace {

using Bytes = std::vector<uint8_t>;

/** What a patch that ends too early, or points outside, throws. */
struct DamagedPatch {};

/** Reads a patch from [position] up to [end]. */
class Reader {
public:
    Reader(const Bytes& data, size_t position, size_t end) : data(data), position(position), end(end) {}

    bool atEnd() const { return position >= end; }
    size_t left() const { return end - position; }

    uint8_t byte() {
        if (atEnd()) throw DamagedPatch();
        return data[position++];
    }

    /** Big endian, as IPS has them. */
    size_t big(int bytes) {
        size_t value = 0;
        for (int i = 0; i < bytes; i++) value = value << 8 | byte();
        return value;
    }

    /** The numbers of BPS and UPS: 7 bits a byte, the last one with its high bit set. */
    uint64_t number() {
        uint64_t value = 0, shift = 1;
        for (int i = 0; i < 9; i++) {
            const auto part = byte();
            value += (part & 0x7F) * shift;
            if (part & 0x80) return value;
            shift <<= 7;
            value += shift;
        }
        throw DamagedPatch();
    }

    void skip(uint64_t count) {
        if (count > left()) throw DamagedPatch();
        position += size_t(count);
    }

    void copyTo(uint8_t* target, size_t count) {
        if (count > left()) throw DamagedPatch();
        if (count > 0) std::memcpy(target, data.data() + position, count);
        position += count;
    }

private:
    const Bytes& data;
    size_t position, end;
};

bool startsWith(const Bytes& data, std::string_view mark) {
    return data.size() >= mark.size() && std::memcmp(data.data(), mark.data(), mark.size()) == 0;
}

uint32_t crcOf(const Bytes& data, size_t size) { return files::crc32(0, data.data(), size); }

/** Little endian, counted from the end: BPS and UPS end with the CRCs of the game, the patched game and the patch. */
uint32_t crcAt(const Bytes& patch, size_t fromEnd) {
    const auto* at = patch.data() + patch.size() - fromEnd;
    return uint32_t(at[0]) | uint32_t(at[1]) << 8 | uint32_t(at[2]) << 16 | uint32_t(at[3]) << 24;
}

constexpr size_t FOOTER = 12;

/**
 * The game as the patch wants it: as it is, without the 512 bytes that old copiers put before SNES games, or with an
 * N64 game's bytes in the cartridge's order (.z64). Nothing if it's another game.
 */
std::optional<Bytes> gameFor(const Bytes& game, uint32_t crc) {
    if (crcOf(game, game.size()) == crc) return game;
    constexpr size_t COPIER_HEADER = 512;
    if (game.size() % 1024 == COPIER_HEADER) {
        Bytes plain(game.begin() + COPIER_HEADER, game.end());
        if (crcOf(plain, plain.size()) == crc) return plain;
    }
    const size_t swapped = startsWith(game, "\x37\x80\x40\x12") ? 2 : startsWith(game, "\x40\x12\x37\x80") ? 4 : 0;
    if (swapped != 0 && game.size() % swapped == 0) {
        auto ordered = game;
        for (size_t i = 0; i < ordered.size(); i += swapped) std::reverse(ordered.begin() + ptrdiff_t(i), ordered.begin() + ptrdiff_t(i + swapped));
        if (crcOf(ordered, ordered.size()) == crc) return ordered;
    }
    return std::nullopt;
}

Bytes applyBps(const Bytes& game, const Bytes& patch) {
    Reader reader(patch, 4, patch.size() - FOOTER);
    if (reader.number() != game.size()) throw DamagedPatch();
    const auto size = reader.number();
    if (size > MAX_SIZE) throw DamagedPatch();
    reader.skip(reader.number());
    Bytes result(static_cast<size_t>(size));
    size_t written = 0;
    // Where the copies read from: they go on from the last one.
    int64_t fromGame = 0, fromResult = 0;
    const auto move = [&](int64_t& place) {
        const auto by = reader.number();
        place += by & 1 ? -int64_t(by >> 1) : int64_t(by >> 1);
    };
    while (!reader.atEnd()) {
        const auto action = reader.number();
        const auto length = (action >> 2) + 1;
        if (length > result.size() - written) throw DamagedPatch();
        const auto count = static_cast<size_t>(length);
        const auto inside = [&](int64_t place, size_t limit) { return place >= 0 && uint64_t(place) <= limit && count <= limit - size_t(place); };
        switch (action & 3) {
            case 0:
                if (!inside(int64_t(written), game.size())) throw DamagedPatch();
                std::memcpy(result.data() + written, game.data() + written, count);
                break;
            case 1:
                reader.copyTo(result.data() + written, count);
                break;
            case 2:
                move(fromGame);
                if (!inside(fromGame, game.size())) throw DamagedPatch();
                std::memcpy(result.data() + written, game.data() + fromGame, count);
                fromGame += int64_t(count);
                break;
            default:
                move(fromResult);
                if (fromResult < 0 || uint64_t(fromResult) >= written) throw DamagedPatch();
                // One by one: it can read what it has just written.
                for (size_t i = 0; i < count; i++) result[written + i] = result[size_t(fromResult++)];
        }
        written += count;
    }
    if (written != result.size()) throw DamagedPatch();
    return result;
}

Bytes applyUps(Bytes game, const Bytes& patch) {
    Reader reader(patch, 4, patch.size() - FOOTER);
    if (reader.number() != game.size()) throw DamagedPatch();
    const auto size = reader.number();
    if (size > MAX_SIZE) throw DamagedPatch();
    // What's past the new end is read too, and then cut.
    const auto most = std::max(game.size(), static_cast<size_t>(size));
    game.resize(most);
    size_t at = 0;
    while (!reader.atEnd()) {
        const auto skipped = reader.number();
        if (skipped > most - at) throw DamagedPatch();
        at += static_cast<size_t>(skipped);
        // Up to a 0, which counts as a byte of the game.
        while (const auto change = reader.byte()) {
            if (at >= most) throw DamagedPatch();
            game[at++] ^= change;
        }
        // The last 0 can be just past the end.
        if (at < most) at++;
    }
    game.resize(static_cast<size_t>(size));
    return game;
}

Bytes applyIps(Bytes game, const Bytes& patch) {
    Reader reader(patch, 5, patch.size());
    constexpr size_t END = 0x454F46; // "EOF"
    while (true) {
        const auto at = reader.big(3);
        // Unless it's a change at that very place.
        if (at == END && (reader.left() == 0 || reader.left() == 3)) break;
        const auto size = reader.big(2);
        const auto count = size != 0 ? size : reader.big(2);
        if (at + count > game.size()) game.resize(at + count);
        if (size != 0) reader.copyTo(game.data() + at, count);
        else std::fill_n(game.begin() + ptrdiff_t(at), count, reader.byte());
    }
    // Some also cut the game.
    if (!reader.atEnd()) {
        const auto size = reader.big(3);
        if (size < game.size()) game.resize(size);
    }
    return game;
}

/** BPS and UPS, which know their game. */
Result applyChecked(Bytes& game, const Bytes& patch, Bytes (*apply)(const Bytes&, const Bytes&)) {
    if (patch.size() < 4 + FOOTER || crcOf(patch, patch.size() - 4) != crcAt(patch, 4)) return Result::Damaged;
    const auto wanted = gameFor(game, crcAt(patch, 12));
    if (!wanted) return crcOf(game, game.size()) == crcAt(patch, 8) ? Result::AlreadyApplied : Result::WrongGame;
    auto patched = apply(*wanted, patch);
    if (crcOf(patched, patched.size()) != crcAt(patch, 8)) return Result::Damaged;
    game = std::move(patched);
    return Result::Applied;
}

constexpr std::array EXTENSIONS = {".bps", ".ups", ".ips", ".BPS", ".UPS", ".IPS"};

} // namespace

bool canPatch(const std::string& gameFileName) {
    static constexpr std::array<std::string_view, 14> OTHERS = {
            "zip", "7z", "cue", "m3u", "chd", "pbp", "cso", "ccd", "gdi", "cdi", "toc", "mds", "dosz", "rvz"};
    const auto dot = gameFileName.rfind('.');
    if (dot == std::string::npos) return false;
    return std::find(OTHERS.begin(), OTHERS.end(), files::lowercase(gameFileName.substr(dot + 1))) == OTHERS.end();
}

std::vector<std::string> patchNames(const std::string& gameFileName) {
    const auto stem = gameFileName.substr(0, gameFileName.rfind('.'));
    std::vector<std::string> names;
    for (const auto* extension : EXTENSIONS) names.push_back(stem + extension);
    return names;
}

Result applyPatch(Bytes& game, const Bytes& patch) {
    if (game.size() > MAX_SIZE) return Result::WrongGame;
    try {
        if (startsWith(patch, "BPS1")) return applyChecked(game, patch, applyBps);
        if (startsWith(patch, "UPS1")) return applyChecked(game, patch, [](const Bytes& from, const Bytes& with) { return applyUps(from, with); });
        if (startsWith(patch, "PATCH")) {
            game = applyIps(game, patch);
            return Result::Applied;
        }
    } catch (const DamagedPatch&) {
    }
    return Result::Damaged;
}

} // namespace lemuroid::patches
