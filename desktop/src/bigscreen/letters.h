// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <functional>
#include <string>
#include <string_view>

/** What ImGui, which draws one letter after another, doesn't know of some languages. */
namespace bigscreen {

size_t lettersIn(std::string_view text);

/** The lines of a text, without the empty ones, in one with [between] between them. At most [most] letters. */
std::string inOneLine(std::string_view text, char between, size_t most);

/** Has Arabic or Hebrew. */
bool hasRightToLeft(std::string_view text);
/** By its first letter. */
bool isRightToLeft(std::string_view text);

/** Arabic's letters as they look next to the ones around them, still in the order they're read in. The rest, as it is. */
std::string joined(std::string_view text);

/** A line of joined() text in the order it's drawn in, from left to right. */
std::string drawingOrder(std::string_view line);

/**
 * Where the line that starts at [from] ends, for one at most [wide]: after a word, or after any Chinese or Japanese
 * letter that may end one. [next]: where the next line starts.
 */
size_t lineEnd(std::string_view text, size_t from, float wide, const std::function<float(char32_t)>& widthOf, size_t& next);

} // namespace bigscreen
