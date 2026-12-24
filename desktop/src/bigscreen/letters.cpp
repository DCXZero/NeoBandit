// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "letters.h"

#include <algorithm>
#include <array>
#include <vector>

namespace bigscreen {

namespace {

char32_t next(std::string_view text, size_t& at) {
    const auto first = static_cast<unsigned char>(text[at++]);
    int more = first >= 0xf0 ? 3 : first >= 0xe0 ? 2 : first >= 0xc0 ? 1 : 0;
    char32_t letter = more == 3 ? first & 7 : more == 2 ? first & 15 : more == 1 ? first & 31 : first;
    for (; more > 0 && at < text.size() && (text[at] & 0xc0) == 0x80; more--) letter = letter << 6 | char32_t(text[at++] & 0x3f);
    return letter;
}

std::vector<char32_t> lettersOf(std::string_view text) {
    std::vector<char32_t> letters;
    for (size_t at = 0; at < text.size();) letters.push_back(next(text, at));
    return letters;
}

void add(std::string& text, char32_t letter) {
    if (letter < 0x80) return void(text += char(letter));
    if (letter < 0x800) {
        text += char(0xc0 | letter >> 6);
    } else {
        if (letter < 0x10000) {
            text += char(0xe0 | letter >> 12);
        } else {
            text += char(0xf0 | letter >> 18);
            text += char(0x80 | (letter >> 12 & 0x3f));
        }
        text += char(0x80 | (letter >> 6 & 0x3f));
    }
    text += char(0x80 | (letter & 0x3f));
}

std::string textOf(const std::vector<char32_t>& letters) {
    std::string text;
    for (const auto each : letters) add(text, each);
    return text;
}

constexpr bool isRight(char32_t letter) {
    return (letter >= 0x590 && letter < 0x660) || (letter >= 0x66e && letter < 0x6f0) || (letter >= 0x6fa && letter < 0x780) || (letter >= 0xfb1d && letter < 0xfe00) || (letter >= 0xfe70 && letter < 0xff00);
}
constexpr bool isDigit(char32_t letter) { return (letter >= '0' && letter <= '9') || (letter >= 0x660 && letter < 0x66a) || (letter >= 0x6f0 && letter < 0x6fa); }
constexpr bool isLeft(char32_t letter) {
    return (letter >= 'A' && letter <= 'Z') || (letter >= 'a' && letter <= 'z') || (letter >= 0xc0 && letter < 0x590 && letter != 0xd7 && letter != 0xf7) || (letter >= 0x780 && letter < 0x2000) ||
           (letter >= 0x3040 && letter < 0xfb1d);
}
/** Vowel marks: people read without them, and here they'd be next to their letter instead of over it. */
constexpr bool isMark(char32_t letter) { return (letter >= 0x591 && letter <= 0x5c7 && letter != 0x5be && letter != 0x5c0 && letter != 0x5c3 && letter != 0x5c6) || (letter >= 0x64b && letter <= 0x65f) || letter == 0x670; }

/** Its form on its own, which the last, first and middle ones follow, and how many there are: 2 don't join the next letter. */
struct Forms {
    char32_t letter, alone;
    int count;
};
constexpr std::array<Forms, 42> FORMS = {{
    {0x621, 0xfe80, 1}, {0x622, 0xfe81, 2}, {0x623, 0xfe83, 2}, {0x624, 0xfe85, 2}, {0x625, 0xfe87, 2}, {0x626, 0xfe89, 4}, {0x627, 0xfe8d, 2}, {0x628, 0xfe8f, 4}, {0x629, 0xfe93, 2},
    {0x62a, 0xfe95, 4}, {0x62b, 0xfe99, 4}, {0x62c, 0xfe9d, 4}, {0x62d, 0xfea1, 4}, {0x62e, 0xfea5, 4}, {0x62f, 0xfea9, 2}, {0x630, 0xfeab, 2}, {0x631, 0xfead, 2}, {0x632, 0xfeaf, 2},
    {0x633, 0xfeb1, 4}, {0x634, 0xfeb5, 4}, {0x635, 0xfeb9, 4}, {0x636, 0xfebd, 4}, {0x637, 0xfec1, 4}, {0x638, 0xfec5, 4}, {0x639, 0xfec9, 4}, {0x63a, 0xfecd, 4}, {0x641, 0xfed1, 4},
    {0x642, 0xfed5, 4}, {0x643, 0xfed9, 4}, {0x644, 0xfedd, 4}, {0x645, 0xfee1, 4}, {0x646, 0xfee5, 4}, {0x647, 0xfee9, 4}, {0x648, 0xfeed, 2}, {0x649, 0xfeef, 2}, {0x64a, 0xfef1, 4},
    // Those of Persian and Urdu, in names of games.
    {0x67e, 0xfb56, 4}, {0x686, 0xfb7a, 4}, {0x698, 0xfb8a, 2}, {0x6a9, 0xfb8e, 4}, {0x6af, 0xfb92, 4}, {0x6cc, 0xfbfc, 4},
}};
const Forms* formsOf(char32_t letter) {
    const auto found = std::ranges::find(FORMS, letter, &Forms::letter);
    return found != FORMS.end() ? &*found : nullptr;
}
constexpr char32_t TATWEEL = 0x640, LAM = 0x644;
/** Lam and the alef after it are one. */
constexpr char32_t withLam(char32_t alef) { return alef == 0x622 ? 0xfef5 : alef == 0x623 ? 0xfef7 : alef == 0x625 ? 0xfef9 : alef == 0x627 ? 0xfefb : 0; }

char32_t mirrored(char32_t letter) {
    static constexpr std::u32string_view PAIRS = U"()[]{}<>\u00ab\u00bb\u2039\u203a";
    const auto at = PAIRS.find(letter);
    return at == std::u32string_view::npos ? letter : PAIRS[at ^ 1];
}

/** Written without spaces: a line may end after any of them. */
constexpr bool standsAlone(char32_t letter) { return (letter >= 0x2e80 && letter < 0xa4d0) || (letter >= 0xf900 && letter < 0xfb00) || (letter >= 0xff00 && letter < 0xffa0) || (letter >= 0x20000 && letter < 0x30000); }
/** Not at the start of a line. */
bool followsOthers(char32_t letter) {
    static constexpr std::u32string_view ALL = U"、。，．・：；？！）」』】〉》〕］｝ー々ぁぃぅぇぉっゃゅょゎァィゥェォッャュョヮヵヶ…,.:;?!)]}%\u201d\u2019";
    return ALL.find(letter) != std::u32string_view::npos;
}
/** Not at the end of one. */
bool leadsOthers(char32_t letter) {
    static constexpr std::u32string_view ALL = U"（「『【〈《〔［｛([{\u201c\u2018";
    return ALL.find(letter) != std::u32string_view::npos;
}

} // namespace

size_t lettersIn(std::string_view text) { return size_t(std::ranges::count_if(text, [](char each) { return (each & 0xc0) != 0x80; })); }

std::string inOneLine(std::string_view text, char between, size_t most) {
    std::string line;
    // What goes before the next letter, if there's one.
    char gap = 0;
    size_t letters = 0;
    for (size_t at = 0; at < text.size();) {
        size_t next = at + 1;
        while (next < text.size() && (text[next] & 0xc0) == 0x80) next++;
        const auto letter = text.substr(at, next - at);
        at = next;
        const auto first = static_cast<unsigned char>(letter.front());
        if (first == '\n' || first == '\r') {
            gap = between;
        } else if (first == ' ' || first == '\t') {
            if (gap == 0) gap = ' ';
        } else if (first >= ' ' && first != 0x7f) {
            const bool apart = gap != 0 && !line.empty();
            letters += apart ? 2 : 1;
            if (letters > most) break;
            if (apart) line += gap;
            line += letter;
            gap = 0;
        }
    }
    return line;
}

bool hasRightToLeft(std::string_view text) {
    // They all start with one of these.
    if (std::ranges::none_of(text, [](char each) { const auto byte = static_cast<unsigned char>(each); return (byte >= 0xd6 && byte <= 0xdd) || byte == 0xef; })) return false;
    return std::ranges::any_of(lettersOf(text), isRight);
}

bool isRightToLeft(std::string_view text) {
    for (size_t at = 0; at < text.size();) {
        const auto letter = next(text, at);
        if (isRight(letter)) return true;
        if (isLeft(letter)) return false;
    }
    return false;
}

std::string joined(std::string_view whole) {
    std::string text(whole);
    // The narrow space some languages have in their times isn't in the font.
    for (size_t at; (at = text.find("\u202f")) != std::string::npos;) text.replace(at, 3, " ");
    if (!hasRightToLeft(text)) return text;
    auto letters = lettersOf(text);
    std::erase_if(letters, isMark);
    std::vector<char32_t> result;
    const auto joinsNext = [](char32_t letter) {
        const auto* forms = formsOf(letter);
        return letter == TATWEEL || (forms != nullptr && forms->count == 4);
    };
    for (size_t i = 0; i < letters.size(); i++) {
        const auto* forms = formsOf(letters[i]);
        if (forms == nullptr) {
            result.push_back(letters[i]);
            continue;
        }
        const bool before = forms->count > 1 && i > 0 && joinsNext(letters[i - 1]);
        if (const auto both = letters[i] == LAM && i + 1 < letters.size() ? withLam(letters[i + 1]) : 0; both != 0) {
            result.push_back(both + (before ? 1 : 0));
            i++;
            // It joins nothing after it: what follows sees the alef.
            continue;
        }
        const auto* follows = i + 1 < letters.size() ? formsOf(letters[i + 1]) : nullptr;
        const bool after = forms->count == 4 && i + 1 < letters.size() && (letters[i + 1] == TATWEEL || (follows != nullptr && follows->count > 1));
        result.push_back(forms->alone + (before ? 1 : 0) + (after ? 2 : 0));
    }
    return textOf(result);
}

std::string drawingOrder(std::string_view line) {
    if (!hasRightToLeft(line)) return std::string(line);
    auto letters = lettersOf(line);
    const int count = int(letters.size()), base = isRightToLeft(line) ? 1 : 0;
    // Unicode's own rules, without what only marks inside of the text ask for.
    enum class Kind { Left, Right, Number, Other };
    std::vector<Kind> kinds;
    for (const auto each : letters) kinds.push_back(isRight(each) ? Kind::Right : isDigit(each) ? Kind::Number : isLeft(each) ? Kind::Left : Kind::Other);
    for (int i = 0; i < count; i++) {
        if (kinds[size_t(i)] != Kind::Other) continue;
        const auto letter = letters[size_t(i)];
        const bool before = i > 0 && kinds[size_t(i - 1)] == Kind::Number, after = i + 1 < count && isDigit(letters[size_t(i + 1)]);
        const bool joins = letter == '.' || letter == ',' || letter == ':' || letter == '/' || letter == '-' || letter == '+';
        const bool sign = letter == '%' || letter == '$' || letter == '#' || letter == 0xb0 || letter == 0x20ac;
        if ((joins && before && after) || (sign && (before || after))) kinds[size_t(i)] = Kind::Number;
    }
    // Numbers in a text from the left are part of it.
    auto last = base == 1 ? Kind::Right : Kind::Left;
    for (auto& each : kinds) {
        if (each == Kind::Left || each == Kind::Right) last = each;
        else if (each == Kind::Number && last == Kind::Left) each = Kind::Left;
    }
    std::vector<int> levels(letters.size(), base);
    for (int i = 0; i < count;) {
        const auto kind = kinds[size_t(i)];
        if (kind != Kind::Other) {
            levels[size_t(i++)] = kind == Kind::Right ? 1 : kind == Kind::Number ? 2 : base == 1 ? 2 : 0;
            continue;
        }
        int end = i;
        while (end < count && kinds[size_t(end)] == Kind::Other) end++;
        const auto side = [&](int at) { return at < 0 || at >= count ? (base == 1 ? Kind::Right : Kind::Left) : kinds[size_t(at)] == Kind::Left ? Kind::Left : Kind::Right; };
        if (side(i - 1) == side(end)) std::fill(levels.begin() + i, levels.begin() + end, side(end) == Kind::Right ? 1 : base == 1 ? 2 : 0);
        i = end;
    }
    for (int i = 0; i < count; i++) if (levels[size_t(i)] == 1) letters[size_t(i)] = mirrored(letters[size_t(i)]);
    for (int level = 2; level > 0; level--) {
        for (int i = 0; i < count;) {
            int end = i;
            while (end < count && levels[size_t(end)] >= level) end++;
            if (end > i) std::reverse(letters.begin() + i, letters.begin() + end);
            i = std::max(end, i + 1);
        }
    }
    return textOf(letters);
}

size_t lineEnd(std::string_view text, size_t from, float wide, const std::function<float(char32_t)>& widthOf, size_t& nextLine) {
    float used = 0;
    // The last place where it can end.
    size_t end = from, after = from;
    char32_t before = 0;
    for (size_t at = from; at < text.size();) {
        const size_t here = at;
        const auto letter = next(text, at);
        if (letter == '\n') {
            nextLine = at;
            return here;
        }
        if (letter == ' ') {
            if (before != ' ') end = here;
            after = at;
        } else if (before != 0 && before != ' ' && !followsOthers(letter) && !leadsOthers(before) && (standsAlone(letter) || standsAlone(before) || before == '/' || before == '\\')) {
            end = after = here;
        }
        used += widthOf(letter);
        before = letter;
        if (used <= wide || letter == ' ') continue;
        // Not even a word fits: as many letters as there's room for.
        if (end == from) end = after = here > from ? here : at;
        while (after < text.size() && text[after] == ' ') after++;
        nextLine = after;
        return end;
    }
    nextLine = text.size();
    return text.size();
}

} // namespace bigscreen
