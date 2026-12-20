// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: ASCII character rules that don't depend on the C locale (std::tolower and friends
// do: a desktop toolkit may set it from the system, and a single-byte locale would change bytes of
// UTF-8 text).
#pragma once

#include <string>

namespace lemuroid::ascii {

constexpr char lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }
constexpr char upper(char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; }
constexpr bool isDigit(char c) { return c >= '0' && c <= '9'; }
constexpr bool isAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
constexpr bool isAlnum(char c) { return isAlpha(c) || isDigit(c); }

inline std::string lowercase(std::string text) {
    for (char& c : text) c = lower(c);
    return text;
}

} // namespace lemuroid::ascii
