// SPDX-License-Identifier: GPL-3.0-or-later

#include "remaps.h"

#include <cctype>
#include <optional>

#include "catalog/catalog.h"

namespace lemuroid::input {

namespace {

/** RetroArch's button names, as RetroPad ids. */
const std::map<std::string, int>& buttonNames() {
    static const std::map<std::string, int> names = {
            {"b", 0}, {"y", 1}, {"select", 2}, {"start", 3}, {"up", 4}, {"down", 5}, {"left", 6}, {"right", 7},
            {"a", 8}, {"x", 9}, {"l", 10}, {"r", 11}, {"l2", 12}, {"r2", 13}, {"l3", 14}, {"r3", 15},
    };
    return names;
}

constexpr int RETROPAD_BUTTONS = 16;

bool isSpace(char c) {
    // Java's \s: [ \t\n\x0B\f\r].
    return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r';
}

bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

/** A run of digits as an int, if it fits. */
std::optional<int> toInt(const std::string& digits, bool negative) {
    long long value = 0;
    for (char c : digits) {
        value = value * 10 + (c - '0');
        if (value > 2147483648LL) return std::nullopt;
    }
    if (negative) value = -value;
    if (value > 2147483647LL) return std::nullopt;
    return static_cast<int>(value);
}

struct Line {
    std::string player;
    std::string button;
    std::string target;
    bool negative = false;
    size_t end = 0;
};

/**
 * Matches (?m)^\s*input_player(\d+)_btn_([a-z0-9]+)\s*=\s*"?(-?\d+)"? at [start] (a line start).
 */
std::optional<Line> matchLine(const std::string& text, size_t start) {
    Line line;
    size_t i = start;
    while (i < text.size() && isSpace(text[i])) i++;
    static const std::string head = "input_player";
    if (text.compare(i, head.size(), head) != 0) return std::nullopt;
    i += head.size();
    while (i < text.size() && isDigit(text[i])) line.player.push_back(text[i++]);
    if (line.player.empty()) return std::nullopt;
    static const std::string btn = "_btn_";
    if (text.compare(i, btn.size(), btn) != 0) return std::nullopt;
    i += btn.size();
    while (i < text.size() && ((text[i] >= 'a' && text[i] <= 'z') || isDigit(text[i]))) line.button.push_back(text[i++]);
    if (line.button.empty()) return std::nullopt;
    while (i < text.size() && isSpace(text[i])) i++;
    if (i >= text.size() || text[i] != '=') return std::nullopt;
    i++;
    while (i < text.size() && isSpace(text[i])) i++;
    if (i < text.size() && text[i] == '"') i++;
    if (i < text.size() && text[i] == '-') {
        line.negative = true;
        i++;
    }
    while (i < text.size() && isDigit(text[i])) line.target.push_back(text[i++]);
    if (line.target.empty()) return std::nullopt;
    if (i < text.size() && text[i] == '"') i++;
    line.end = i;
    return line;
}

} // namespace

Remaps parseRemaps(const std::string& text) {
    Remaps result;
    size_t position = 0;
    while (position <= text.size()) {
        auto line = matchLine(text, position);
        size_t next;
        if (line) {
            next = line->end;
            auto player = toInt(line->player, false);
            auto button = buttonNames().find(line->button);
            auto target = toInt(line->target, line->negative);
            if (player && button != buttonNames().end() && target) {
                int port = *player - 1;
                int source = button->second;
                int to = *target < 0 ? NO_BUTTON : *target;
                if (to < RETROPAD_BUTTONS && to != source && port >= 0) result[port][source] = to;
            }
            // The next match starts at a line start at or after this one's end.
            if (next > 0 && text[next - 1] == '\n') {
                position = next;
                continue;
            }
        } else {
            next = position;
        }
        size_t newline = text.find('\n', next);
        if (newline == std::string::npos) break;
        position = newline + 1;
    }
    return result;
}

std::vector<std::string> remapFolders(const std::string& coreId) {
    static const std::map<std::string, std::string> retroArchNames = {
            {"FBNEO", "FinalBurn Neo"},
            {"MAME2003PLUS", "MAME 2003-Plus"},
            {"SNES9X", "Snes9x"},
            {"FCEUMM", "FCEUmm"},
            {"GENESIS_PLUS_GX", "Genesis Plus GX"},
            {"GAMBATTE", "Gambatte"},
            {"MGBA", "mGBA"},
            {"MUPEN64_PLUS_NEXT", "Mupen64Plus-Next"},
            {"PCSX_REARMED", "PCSX-ReARMed"},
            {"PPSSPP", "PPSSPP"},
            {"MELONDS", "melonDS DS"},
            {"STELLA", "Stella"},
            {"PICODRIVE", "PicoDrive"},
            {"FLYCAST", "Flycast"},
    };
    std::vector<std::string> folders;
    auto found = retroArchNames.find(coreId);
    if (found != retroArchNames.end()) folders.push_back(found->second);
    if (const auto* core = catalog::findCore(coreId)) {
        if (folders.empty() || folders.front() != core->displayName) folders.push_back(core->displayName);
    }
    return folders;
}

} // namespace lemuroid::input
