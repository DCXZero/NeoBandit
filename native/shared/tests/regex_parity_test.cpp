// SPDX-License-Identifier: GPL-3.0-or-later
// The hand-written matchers that replaced std::regex, against std::regex on random text.

#include "doctest.h"
#include "bios/bios.h"
#include "library/filegroups.h"
#include "saves/coresaves.h"
#include "saves/saves.h"
#include "scanner/serialscanner.h"

#include <random>
#include <regex>

using namespace lemuroid;

namespace {

std::string randomText(std::mt19937& random, const std::vector<std::string>& pieces, int maxPieces) {
    std::string text;
    int count = std::uniform_int_distribution<int>(0, maxPieces)(random);
    for (int i = 0; i < count; i++) text += pieces[std::uniform_int_distribution<size_t>(0, pieces.size() - 1)(random)];
    return text;
}

std::vector<std::string> firstGroups(const std::string& text, const std::regex& pattern) {
    std::vector<std::string> result;
    // Lines as filegroups splits them: at \n, \r\n or \r, without a last empty one.
    std::vector<std::string> lines;
    std::string current;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '\n' || text[i] == '\r') {
            lines.push_back(current);
            current.clear();
            if (text[i] == '\r' && i + 1 < text.size() && text[i + 1] == '\n') i++;
        } else {
            current += text[i];
        }
    }
    if (!current.empty()) lines.push_back(current);
    for (const auto& line : lines) {
        std::smatch match;
        if (!std::regex_search(line, match, pattern)) continue;
        for (size_t group = 1; group < match.size(); group++) {
            if (match[group].matched && match[group].length() > 0) {
                result.push_back(match[group].str());
                break;
            }
        }
    }
    return result;
}

} // namespace

TEST_CASE("Hand-written matchers equal the regexes they replaced") {
    std::mt19937 random(12345);
    const int RUNS = 20000;

    SUBCASE("PlayStation serials") {
        std::regex first("^([A-Z]+)-?([0-9]+)");
        std::regex second("^([A-Z]+)_?([0-9]{3})\\.([0-9]{2})");
        std::vector<std::string> pieces = {"S", "LUS", "a", "-", "_", ".", "0", "12", "345", " ", "\xC3\xA9", "\r"};
        for (int i = 0; i < RUNS; i++) {
            std::string text = randomText(random, pieces, 8);
            std::optional<std::string> expected;
            std::smatch match;
            if (std::regex_search(text, match, first)) expected = match[1].str() + "-" + match[2].str();
            else if (std::regex_search(text, match, second)) expected = match[1].str() + "-" + match[2].str() + match[3].str();
            CHECK_MESSAGE(scanner::parsePSXSerial(text) == expected, text);
        }
    }

    SUBCASE("Sega CD serials") {
        std::regex pattern("([A-Z]+)?-?([0-9]+) ?-?([0-9]*)");
        std::vector<std::string> pieces = {"GM", "T", "x", "-", " ", "0", "45", "00", "\xC3", "\r"};
        for (int i = 0; i < RUNS; i++) {
            std::string text = randomText(random, pieces, 8);
            std::optional<std::array<std::string, 3>> expected;
            std::smatch match;
            if (std::regex_search(text, match, pattern)) expected = std::array<std::string, 3> {match[1].str(), match[2].str(), match[3].str()};
            CHECK_MESSAGE(scanner::segaCdSerialParts(text) == expected, text);
        }
    }

    SUBCASE("BIOS title labels") {
        std::regex pattern("\\(([A-Za-z]+)\\)");
        std::vector<std::string> pieces = {"(", ")", "Europe", "J", "1", " ", "[", "\xC3\xA9"};
        for (int i = 0; i < RUNS; i++) {
            std::string text = randomText(random, pieces, 10);
            std::vector<std::string> expected;
            for (auto it = std::sregex_iterator(text.begin(), text.end(), pattern); it != std::sregex_iterator(); ++it) {
                expected.push_back((*it)[1].str());
            }
            CHECK_MESSAGE(bios::titleLabels(text) == expected, text);
        }
    }

    SUBCASE("cue and gdi track lists") {
        std::regex cue("FILE \"(.*)\"");
        std::regex gdi(R"re(^\s*\d+\s+\d+\s+\d+\s+\d+\s+(?:"([^"]+)"|(\S+)))re");
        std::vector<std::string> pieces = {"FILE \"", "FILE ", "\"", "a.bin", " ", "\t", "\r", "\n", "1", "23", "x", "\v"};
        for (int i = 0; i < RUNS; i++) {
            std::string text = randomText(random, pieces, 14);
            CHECK_MESSAGE(filegroups::cueTracks(text) == firstGroups(text, cue), text);
            CHECK_MESSAGE(filegroups::gdiTracks(text) == firstGroups(text, gdi), text);
        }
    }

    SUBCASE("State names") {
        std::regex suffix(R"(\.state(\d|\.auto)$)");
        std::vector<std::string> pieces = {"game", ".state", ".auto", "1", "12", ".metadata", ".", "x"};
        for (int i = 0; i < RUNS; i++) {
            std::string text = randomText(random, pieces, 6);
            std::string name = text;
            const std::string metadata = ".metadata";
            if (name.size() >= metadata.size() && name.compare(name.size() - metadata.size(), metadata.size(), metadata) == 0) {
                name.resize(name.size() - metadata.size());
            }
            std::optional<std::string> expected;
            std::smatch match;
            if (std::regex_search(name, match, suffix)) expected = name.substr(0, static_cast<size_t>(match.position(0)));
            CHECK_MESSAGE(saves::stateStem(text) == expected, text);
        }
    }

    SUBCASE("Core save paths") {
        std::regex azahar(R"(^azahar/sdmc/nintendo 3ds/[^/]+/[^/]+/(title/[^/]+/[^/]+/data|extdata)(/|$))");
        std::regex backup(R"(\.bak\d+$)");
        std::vector<std::string> pieces = {"azahar", "/", "sdmc", "nintendo 3ds", "title", "data", "extdata", "0004", "x", ".bak", "3", "save.bin"};
        for (int i = 0; i < RUNS; i++) {
            std::string path = randomText(random, pieces, 12);
            std::string file = randomText(random, pieces, 2);
            bool expectedBackup = path == file || (path.compare(0, file.size() + 4, file + ".bak") == 0 && std::regex_search(path, backup));
            CHECK_MESSAGE(coresaves::isFileOrBackup(path, file) == expectedBackup, std::string(path + " | " + file));
            // isCoreSave's Azahar rule, for paths under azahar/ (other rules are unchanged).
            if (path.rfind("azahar/", 0) == 0 && path.find(".bak") == std::string::npos && path.find("cache") == std::string::npos) {
                bool parentOk = true;
                auto slash = path.rfind('/');
                if (slash != std::string::npos) {
                    std::string parent = path.substr(0, slash);
                    parentOk = coresaves::isCoreSaveFolder(parent);
                }
                if (parentOk && path.find(".srm") == std::string::npos && path.find(".tmp") == std::string::npos) {
                    CHECK_MESSAGE(coresaves::isCoreSave(path, 10) == std::regex_search(path, azahar), path);
                }
            }
        }
    }
}

TEST_CASE("Very long track list lines") {
    // std::regex recursed once per character here, so a long line could overflow the stack.
    std::string name(4 * 1024 * 1024, 'a');
    CHECK(filegroups::cueTracks("FILE \"" + name + "\" BINARY") == std::vector<std::string> {name});
    CHECK(filegroups::gdiTracks("1 0 4 2352 " + name + " 0") == std::vector<std::string> {name});
}
