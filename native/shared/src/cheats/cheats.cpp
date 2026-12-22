// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: Cheat.kt, ChtFile.kt, CheatFileImport.kt, CheatIndex.kt, CheatStore.kt, FbneoCheats.kt.

#include "cheats.h"
#include "../util/ascii.h"

#include <algorithm>
#include <charconv>
#include <climits>
#include <map>
#include <optional>
#include <set>
#include <string_view>
#include <tuple>

#include "../util/files.h"

namespace lemuroid::cheats {

namespace {

const char* const CODE_SEPARATOR = "+";
const char* const CUSTOM_KEY = "lemuroids_custom";
const char* const PINNED_KEY = "lemuroids_pinned";
constexpr size_t MAX_INDEX_FILES = 4;

bool isSpace(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

std::string trim(const std::string& text) {
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && isSpace(text[begin])) begin++;
    while (end > begin && isSpace(text[end - 1])) end--;
    return text.substr(begin, end - begin);
}

bool startsWith(const std::string& text, const std::string& prefix) {
    return text.compare(0, prefix.size(), prefix) == 0;
}

bool endsWith(const std::string& text, const std::string& suffix) {
    return text.size() >= suffix.size() && text.compare(text.size() - suffix.size(), suffix.size(), suffix) == 0;
}

/** Lines split at "\n", "\r\n" or "\r" (the last one kept even when empty, as Kotlin's lines()). */
std::vector<std::string> allLines(const std::string& text) {
    std::vector<std::string> result;
    std::string current;
    for (size_t i = 0; i < text.size(); i++) {
        char c = text[i];
        if (c == '\n' || c == '\r') {
            result.push_back(current);
            current.clear();
            if (c == '\r' && i + 1 < text.size() && text[i + 1] == '\n') i++;
        } else {
            current += c;
        }
    }
    result.push_back(current);
    return result;
}

std::vector<std::string> split(const std::string& text, char separator) {
    std::vector<std::string> parts;
    size_t start = 0;
    while (true) {
        size_t at = text.find(separator, start);
        parts.push_back(text.substr(start, at == std::string::npos ? std::string::npos : at - start));
        if (at == std::string::npos) return parts;
        start = at + 1;
    }
}

std::optional<int> toInt(const std::string& text) {
    int value = 0;
    const char* begin = text.data();
    const char* end = text.data() + text.size();
    if (begin != end && *begin == '+') begin++; // as Kotlin's toIntOrNull
    auto [ptr, error] = std::from_chars(begin, end, value);
    if (error != std::errc() || ptr != end || begin == end) return std::nullopt;
    return value;
}

std::string unquote(const std::string& value) {
    std::string inner = trim(value);
    if (inner.size() >= 2 && inner.front() == '"' && inner.back() == '"') inner = inner.substr(1, inner.size() - 2);
    // Backslash escapes: \" is a quote, \\ a backslash.
    std::string result;
    for (size_t i = 0; i < inner.size(); i++) {
        if (inner[i] == '\\' && i + 1 < inner.size() && (inner[i + 1] == '\\' || inner[i + 1] == '"')) {
            result += inner[++i];
        } else {
            result += inner[i];
        }
    }
    return result;
}

std::string quote(const std::string& value) {
    std::string result = "\"";
    for (char c : value) {
        if (c == '\\') result += "\\\\";
        else if (c == '"') result += "\\\"";
        else if (c == '\n' || c == '\r') result += ' '; // a line break would split the line
        else result += c;
    }
    return result + "\"";
}

/** "key = value" of a .cht line, if it is one. */
bool parseLine(const std::string& line, std::string& key, std::string& value) {
    size_t i = 0;
    while (i < line.size() && isSpace(line[i])) i++;
    size_t keyStart = i;
    while (i < line.size() && (ascii::isAlnum(line[i]) || line[i] == '_')) i++;
    if (i == keyStart) return false;
    key = line.substr(keyStart, i - keyStart);
    while (i < line.size() && isSpace(line[i])) i++;
    if (i >= line.size() || line[i] != '=') return false;
    value = trim(line.substr(i + 1));
    return true;
}

/** "cheat12_desc" -> 12, "desc". */
bool parseCheatKey(const std::string& key, int& index, std::string& field) {
    if (!startsWith(key, "cheat")) return false;
    size_t i = 5;
    size_t digits = i;
    while (i < key.size() && key[i] >= '0' && key[i] <= '9') i++;
    if (i == digits || i >= key.size() || key[i] != '_') return false;
    auto number = toInt(key.substr(digits, i - digits));
    field = key.substr(i + 1);
    if (!number || field.empty()) return false;
    for (char c : field) {
        if (!((c >= 'a' && c <= 'z') || c == '_')) return false;
    }
    index = *number;
    return true;
}

/** A line "cheatN_code =" or "cheatN_desc =" (how .cht files are told from others). */
bool isChtLine(const std::string& line) {
    std::string key, value;
    int index;
    std::string field;
    return parseLine(line, key, value) && parseCheatKey(key, index, field) && (field == "code" || field == "desc");
}

std::vector<Cheat> parseMgba(const std::string& text) {
    std::vector<Cheat> cheats;
    std::optional<std::string> name;
    std::vector<std::string> lines;
    auto flush = [&] {
        if (!lines.empty()) {
            std::string code;
            for (size_t i = 0; i < lines.size(); i++) code += (i > 0 ? CODE_SEPARATOR : "") + lines[i];
            cheats.push_back(Cheat{.description = name && !name->empty() ? *name : code, .code = code});
        }
        lines.clear();
    };
    for (const auto& raw : allLines(text)) {
        std::string line = trim(raw);
        if (line.empty() || line[0] == '!') continue;
        if (line[0] == '#') {
            flush();
            name = trim(line.substr(1));
        } else {
            lines.push_back(line);
        }
    }
    flush();
    return cheats;
}

std::string removeTags(const std::string& name) {
    // \s*[(\[][^)\]]*[)\]]
    std::string result;
    size_t i = 0;
    while (i < name.size()) {
        size_t spaces = i;
        while (spaces < name.size() && isSpace(name[spaces])) spaces++;
        if (spaces < name.size() && (name[spaces] == '(' || name[spaces] == '[')) {
            size_t close = name.find_first_of(")]", spaces + 1);
            if (close != std::string::npos) {
                i = close + 1;
                continue;
            }
        }
        result += name[i++];
    }
    return result;
}

std::string baseName(const std::string& name) {
    std::string lower = files::lowercase(removeTags(name));
    std::string result;
    for (size_t i = 0; i < lower.size(); i++) {
        char c = lower[i];
        if (c == '&') result += "and";
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) result += c;
    }
    return result;
}

const std::map<std::string, std::string>& regionNames() {
    static const std::map<std::string, std::string> regions = {
        {"usa", "usa"}, {"us", "usa"}, {"u", "usa"}, {"ntsc-u", "usa"},
        {"europe", "europe"}, {"eu", "europe"}, {"eur", "europe"}, {"e", "europe"}, {"pal", "europe"},
        {"uk", "europe"}, {"germany", "europe"}, {"france", "europe"}, {"spain", "europe"}, {"italy", "europe"},
        {"g", "europe"}, {"f", "europe"}, {"s", "europe"}, {"i", "europe"},
        {"japan", "japan"}, {"jp", "japan"}, {"jpn", "japan"}, {"j", "japan"}, {"ntsc-j", "japan"},
        {"korea", "korea"}, {"k", "korea"}, {"asia", "asia"}, {"china", "china"}, {"brazil", "brazil"},
        {"australia", "europe"}, {"world", "world"},
    };
    return regions;
}

std::set<std::string> regions(const std::string& name) {
    std::set<std::string> result;
    size_t i = 0;
    while (i < name.size()) {
        if (name[i] == '(' || name[i] == '[') {
            size_t close = name.find_first_of(")]", i + 1);
            if (close == std::string::npos) break;
            for (const auto& part : split(name.substr(i + 1, close - i - 1), ',')) {
                auto found = regionNames().find(files::lowercase(trim(part)));
                if (found != regionNames().end()) result.insert(found->second);
            }
            i = close + 1;
        } else {
            i++;
        }
    }
    return result;
}

/** Same region scores best, then files with no region (or "World"); other regions last. */
int score(const std::set<std::string>& game, const std::set<std::string>& file) {
    if (!game.empty() && std::any_of(file.begin(), file.end(), [&](auto& region) { return game.count(region) > 0; })) return 2;
    if (file.empty() || file.count("world") || game.empty()) return 1;
    return 0;
}

/** Kotlin's uppercase() for the ASCII letters codes use. */
std::string uppercase(std::string text) {
    for (char& c : text) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return text;
}

} // namespace

std::string codeFromLines(const std::string& text) {
    std::string result;
    for (const auto& line : allLines(text)) {
        std::string trimmed = trim(line);
        if (trimmed.empty()) continue;
        if (!result.empty()) result += CODE_SEPARATOR;
        result += trimmed;
    }
    return result;
}

std::vector<std::string> codeLines(const std::string& code) {
    std::vector<std::string> result;
    for (const auto& part : split(code, '+')) {
        std::string trimmed = trim(part);
        if (!trimmed.empty()) result.push_back(trimmed);
    }
    return result;
}

std::string normalizedCode(const std::string& code) {
    std::string result;
    for (char c : uppercase(code)) {
        if (c != ' ') result += c;
    }
    return result;
}

std::vector<Cheat> parseCht(const std::string& text) {
    std::map<int, std::map<std::string, std::string>> values;
    for (const auto& line : allLines(text)) {
        std::string key, value, field;
        int index = 0;
        if (!parseLine(line, key, value) || !parseCheatKey(key, index, field)) continue;
        values[index][field] = unquote(value);
    }
    std::vector<Cheat> cheats;
    for (const auto& [index, fields] : values) {
        auto get = [&](const char* name) {
            auto found = fields.find(name);
            return found != fields.end() ? std::optional(found->second) : std::nullopt;
        };
        std::string code = trim(get("code").value_or(""));
        if (code.empty()) continue;
        std::string description = trim(get("desc").value_or(""));
        cheats.push_back(Cheat{
            .description = description.empty() ? code : description,
            .code = code,
            .custom = get(CUSTOM_KEY) == "true",
            .pinned = get(PINNED_KEY) == "true",
        });
    }
    return cheats;
}

std::string writeCht(const std::vector<Cheat>& cheats) {
    std::string out = "cheats = " + std::to_string(cheats.size()) + "\n\n";
    for (size_t i = 0; i < cheats.size(); i++) {
        std::string prefix = "cheat" + std::to_string(i) + "_";
        out += prefix + "desc = " + quote(cheats[i].description) + "\n";
        out += prefix + "code = " + quote(cheats[i].code) + "\n";
        out += prefix + "enable = false\n";
        if (cheats[i].custom) out += prefix + CUSTOM_KEY + " = true\n";
        if (cheats[i].pinned) out += prefix + PINNED_KEY + " = true\n";
        out += "\n";
    }
    return out;
}

namespace {

/** Replaces XML's character references (&amp; &lt; &#65; &#x41;...) with their characters (UTF-8). */
std::string xmlText(const std::string& text) {
    std::string out;
    size_t i = 0;
    while (i < text.size()) {
        // The longest ones have 11 characters: a file full of "&" isn't searched to its end each time.
        size_t length = text[i] == '&' ? std::string_view(text).substr(i, 11).find(';') : std::string_view::npos;
        size_t end = i + length;
        if (length == std::string_view::npos) {
            out += text[i++];
            continue;
        }
        std::string name = text.substr(i + 1, end - i - 1);
        static const std::pair<const char*, const char*> named[] = {
            { "amp", "&" }, { "lt", "<" }, { "gt", ">" }, { "quot", "\"" }, { "apos", "'" },
        };
        std::optional<std::string> replacement;
        for (const auto& [key, value] : named) {
            if (name == key) replacement = value;
        }
        if (!replacement && name.size() > 1 && name[0] == '#') {
            bool hex = name[1] == 'x' || name[1] == 'X';
            std::string digits = name.substr(hex ? 2 : 1);
            bool valid = !digits.empty() && digits.size() <= 6 && std::all_of(digits.begin(), digits.end(), [&](char c) {
                return ascii::isDigit(c) || (hex && std::string_view("abcdefABCDEF").find(c) != std::string_view::npos);
            });
            unsigned long point = valid ? std::stoul(digits, nullptr, hex ? 16 : 10) : 0;
            if (valid && point > 0 && point <= 0x10FFFF && (point < 0xD800 || point > 0xDFFF)) {
                std::string utf8;
                if (point < 0x80) {
                    utf8 += char(point);
                } else if (point < 0x800) {
                    utf8 += char(0xC0 | (point >> 6));
                    utf8 += char(0x80 | (point & 0x3F));
                } else if (point < 0x10000) {
                    utf8 += char(0xE0 | (point >> 12));
                    utf8 += char(0x80 | ((point >> 6) & 0x3F));
                    utf8 += char(0x80 | (point & 0x3F));
                } else {
                    utf8 += char(0xF0 | (point >> 18));
                    utf8 += char(0x80 | ((point >> 12) & 0x3F));
                    utf8 += char(0x80 | ((point >> 6) & 0x3F));
                    utf8 += char(0x80 | (point & 0x3F));
                }
                replacement = utf8;
            }
        }
        if (replacement) {
            out += *replacement;
            i = end + 1;
        } else {
            out += text[i++];
        }
    }
    return out;
}

/** The value of attribute [name] in the start tag [tag] (e.g. `cheat type="cb" name="..."`). */
std::optional<std::string> xmlAttribute(const std::string& tag, const std::string& name) {
    // Attribute by attribute, so text inside another attribute's value never matches.
    size_t i = 0;
    while (i < tag.size()) {
        while (i < tag.size() && (isSpace(tag[i]) || tag[i] == '/')) i++;
        size_t nameStart = i;
        while (i < tag.size() && !isSpace(tag[i]) && tag[i] != '=' && tag[i] != '/') i++;
        std::string attribute = tag.substr(nameStart, i - nameStart);
        while (i < tag.size() && isSpace(tag[i])) i++;
        if (i >= tag.size() || tag[i] != '=') {
            if (i == nameStart) i++; // a stray character
            continue;                // an attribute without a value
        }
        i++;
        while (i < tag.size() && isSpace(tag[i])) i++;
        std::string value;
        if (i < tag.size() && (tag[i] == '"' || tag[i] == '\'')) {
            size_t close = tag.find(tag[i], i + 1);
            if (close == std::string::npos) return std::nullopt;
            value = tag.substr(i + 1, close - i - 1);
            i = close + 1;
        } else {
            size_t valueStart = i;
            while (i < tag.size() && !isSpace(tag[i])) i++;
            value = tag.substr(valueStart, i - valueStart);
        }
        if (attribute == name) return xmlText(value);
    }
    return std::nullopt;
}

/** The text of every <[element]>...</[element]> directly in [body], in order. */
std::vector<std::string> xmlElements(const std::string& body, const std::string& element) {
    std::vector<std::string> values;
    const std::string open = "<" + element;
    const std::string close = "</" + element + ">";
    size_t i = 0;
    while ((i = body.find(open, i)) != std::string::npos) {
        size_t nameEnd = i + open.size();
        size_t tagEnd = body.find('>', nameEnd);
        if (tagEnd == std::string::npos) break;
        if (nameEnd < body.size() && body[nameEnd] != '>' && !isSpace(body[nameEnd]) && body[nameEnd] != '/') {
            i = nameEnd; // another element starting with the same letters (e.g. <codes>)
            continue;
        }
        if (body[tagEnd - 1] == '/') { // <code/>
            values.emplace_back();
            i = tagEnd + 1;
            continue;
        }
        size_t end = body.find(close, tagEnd + 1);
        if (end == std::string::npos) break;
        std::string value = body.substr(tagEnd + 1, end - tagEnd - 1);
        if (startsWith(value, "<![CDATA[") && value.size() >= 12 && value.compare(value.size() - 3, 3, "]]>") == 0) {
            value = value.substr(9, value.size() - 12);
        } else {
            value = xmlText(value);
        }
        values.push_back(value);
        i = end + close.size();
    }
    return values;
}

/**
 * GameHacking.org's XML export: <cheat name="..."><code>...</code>...</cheat>. The name may also be a
 * <name> or <description> element. Comments are skipped.
 */
std::vector<Cheat> parseXml(const std::string& text) {
    std::string xml;
    for (size_t i = 0; i < text.size();) {
        if (text.compare(i, 9, "<![CDATA[") == 0) {
            // Kept as it is: "<!--" inside it is text, not a comment.
            size_t end = text.find("]]>", i + 9);
            size_t stop = end == std::string::npos ? text.size() : end + 3;
            xml.append(text, i, stop - i);
            i = stop;
        } else if (text.compare(i, 4, "<!--") == 0) {
            size_t end = text.find("-->", i + 4);
            if (end == std::string::npos) break;
            i = end + 3;
        } else {
            xml += text[i++];
        }
    }
    std::vector<Cheat> cheats;
    size_t i = 0;
    while ((i = xml.find("<cheat", i)) != std::string::npos) {
        size_t nameEnd = i + 6;
        size_t tagEnd = xml.find('>', nameEnd);
        if (tagEnd == std::string::npos) break;
        if (xml[nameEnd] != '>' && !isSpace(xml[nameEnd])) {
            i = nameEnd; // <cheats>
            continue;
        }
        size_t end = xml.find("</cheat>", tagEnd + 1);
        if (end == std::string::npos) break;
        std::string tag = xml.substr(nameEnd, tagEnd - nameEnd);
        std::string body = xml.substr(tagEnd + 1, end - tagEnd - 1);
        i = end + 8;

        std::vector<std::string> lines;
        for (const auto& code : xmlElements(body, "code")) {
            for (const auto& line : allLines(code)) {
                std::string trimmed = trim(line);
                if (!trimmed.empty()) lines.push_back(trimmed);
            }
        }
        if (lines.empty()) continue;
        std::string code;
        for (size_t l = 0; l < lines.size(); l++) code += (l > 0 ? CODE_SEPARATOR : "") + lines[l];

        std::string name = trim(xmlAttribute(tag, "name").value_or(""));
        for (const char* element : { "name", "description" }) {
            if (!name.empty()) break;
            auto values = xmlElements(body, element);
            if (!values.empty()) name = trim(values.front());
        }
        cheats.push_back(Cheat{.description = name.empty() ? code : name, .code = code});
    }
    return cheats;
}

bool looksLikeXml(const std::string& text) {
    size_t first = 0;
    while (first < text.size() && isSpace(text[first])) first++;
    return first < text.size() && text[first] == '<' && text.find("<cheat", first) != std::string::npos;
}

} // namespace

namespace {

/** A placeholder the user fills in ("7E0DBE??", "FF1295:XX", "**65-4FAD"). */
bool isPlaceholder(char c) {
    return std::string_view("?*#xX").find(c) != std::string_view::npos;
}

bool isHexDigit(char c) {
    return ascii::isDigit(c) || isPlaceholder(c) || std::string_view("abcdefABCDEF").find(c) != std::string_view::npos;
}

bool inAlphabet(const std::string& token, std::string_view alphabet) {
    return std::all_of(token.begin(), token.end(), [&](char c) {
        return isPlaceholder(c) || alphabet.find(ascii::upper(c)) != std::string_view::npos;
    });
}

/** One piece of a code line, between spaces, ':' '-' ',' or '.'. */
bool isValidToken(const std::string& token) {
    if (token.empty() || token.size() > 16) return false;
    std::string_view digits = token;
    if (digits.size() > 1 && digits[0] == '$') digits.remove_prefix(1);
    if (digits.size() > 2 && digits[0] == '0' && (digits[1] == 'x' || digits[1] == 'X')) digits.remove_prefix(2);
    if (std::all_of(digits.begin(), digits.end(), isHexDigit)) return true;
    // PSP CWCheat line markers (_L, _M, _C0...).
    if (token[0] == '_' && token.size() <= 3 && std::all_of(token.begin() + 1, token.end(), ascii::isAlnum)) return true;
    // Game Genie: NES (6 or 8 letters), Genesis / Mega Drive and Game Gear (4 or 8, e.g. "ABCD-EFGH").
    if ((token.size() == 6 || token.size() == 8) && inAlphabet(token, "APZLGITYEOXUKSVN")) return true;
    if ((token.size() == 4 || token.size() == 8) && inAlphabet(token, "ABCDEFGHJKLMNPRSTVWXYZ0123456789")) return true;
    return false;
}

} // namespace

bool isValidCodeLine(const std::string& line) {
    std::string trimmed = trim(line);
    if (trimmed.empty() || trimmed.size() > MAX_CODE_LINE_LENGTH) return false;
    std::string token;
    size_t tokens = 0;
    auto flush = [&] {
        if (token.empty()) return true;
        tokens++;
        bool valid = isValidToken(token);
        token.clear();
        return valid;
    };
    for (char c : trimmed) {
        if (isSpace(c) || c == ':' || c == ';' || c == '-' || c == ',' || c == '.') {
            if (!flush()) return false;
        } else {
            token += c;
        }
    }
    return flush() && tokens > 0;
}

bool isValidCode(const std::string& code) {
    auto lines = codeLines(code);
    if (lines.empty() || lines.size() > MAX_CODE_LINES) return false;
    return std::all_of(lines.begin(), lines.end(), isValidCodeLine);
}

std::string cleanDescription(const std::string& description) {
    std::string cleaned;
    for (char c : description) cleaned += static_cast<unsigned char>(c) < 0x20 || c == 0x7F ? ' ' : c;
    cleaned = trim(cleaned);
    if (cleaned.size() > MAX_DESCRIPTION_LENGTH) {
        size_t cut = MAX_DESCRIPTION_LENGTH;
        // Never inside a UTF-8 character.
        while (cut > 0 && (static_cast<unsigned char>(cleaned[cut]) & 0xC0) == 0x80) cut--;
        cleaned = trim(cleaned.substr(0, cut));
    }
    return cleaned;
}

ImportResult importCheats(const std::string& text) {
    ImportResult result;
    if (text.find('\0') != std::string::npos) return result; // not a text file
    for (auto& cheat : parseImport(text)) {
        if (!isValidCode(cheat.code)) {
            result.skipped++;
            continue;
        }
        std::string description = cleanDescription(cheat.description);
        cheat.description = description.empty() ? cheat.code : description;
        if (result.cheats.size() >= MAX_IMPORTED_CHEATS) {
            result.skipped++;
            continue;
        }
        result.cheats.push_back(std::move(cheat));
    }
    return result;
}

std::vector<Cheat> parseImport(const std::string& text) {
    std::string cleaned = startsWith(text, "\xEF\xBB\xBF") ? text.substr(3) : text;
    if (looksLikeXml(cleaned)) return parseXml(cleaned);
    for (const auto& line : allLines(cleaned)) {
        if (isChtLine(line)) return parseCht(cleaned);
    }
    return parseMgba(cleaned);
}

bool looksLikeCht(const std::string& text) {
    return text.find("cheat0_") != std::string::npos;
}

std::string chtFileName(const std::string& gameTitle) {
    std::string name = gameTitle;
    for (char& c : name) {
        if (std::string_view("&*/:`<>?\\|\"").find(c) != std::string_view::npos) c = '_';
    }
    return trim(name) + ".cht";
}

std::vector<Cheat> mergeDownloaded(const std::vector<std::vector<Cheat>>& files) {
    std::vector<Cheat> merged;
    std::set<std::string> codes;
    for (const auto& file : files) {
        for (const auto& cheat : file) {
            if (!codes.insert(normalizedCode(cheat.code)).second) continue;
            Cheat copy = cheat;
            copy.custom = false;
            merged.push_back(copy);
        }
    }
    return merged;
}

std::vector<Cheat> addImported(const std::vector<Cheat>& current, const std::vector<Cheat>& imported, int& added) {
    std::set<std::string> known;
    for (const auto& cheat : current) known.insert(normalizedCode(cheat.code));
    std::vector<Cheat> result = current;
    added = 0;
    for (const auto& cheat : imported) {
        if (!known.insert(normalizedCode(cheat.code)).second) continue;
        Cheat copy = cheat;
        copy.custom = true;
        result.push_back(copy);
        added++;
    }
    return result;
}

std::vector<Cheat> restoreDatabase(const std::vector<Cheat>& current, const std::vector<Cheat>& downloaded, int& restoredCount) {
    std::map<std::string, Cheat> existing; // later ones win, as associateBy
    for (const auto& cheat : current) {
        if (!cheat.custom) existing[normalizedCode(cheat.code)] = cheat;
    }
    std::vector<Cheat> restored;
    std::set<std::string> restoredCodes;
    restoredCount = 0;
    for (const auto& cheat : downloaded) {
        auto code = normalizedCode(cheat.code);
        auto found = existing.find(code);
        restored.push_back(found != existing.end() ? found->second : cheat);
        restoredCodes.insert(normalizedCode(restored.back().code));
        if (found == existing.end()) restoredCount++;
    }
    std::vector<Cheat> result;
    for (const auto& cheat : current) {
        if (cheat.custom) result.push_back(cheat);
    }
    result.insert(result.end(), restored.begin(), restored.end());
    // Database cheats from an older version of the file that aren't in the database any more stay.
    for (const auto& cheat : current) {
        if (!cheat.custom && !restoredCodes.count(normalizedCode(cheat.code))) result.push_back(cheat);
    }
    return result;
}

Index::Index(const std::string& text) {
    std::vector<std::string>* current = nullptr;
    for (const auto& line : allLines(text)) {
        if (!line.empty() && line[0] == '#') {
            std::string system = line.substr(1);
            auto found = std::find_if(systems.begin(), systems.end(), [&](auto& entry) { return entry.first == system; });
            if (found == systems.end()) {
                systems.emplace_back(system, std::vector<std::string>());
                current = &systems.back().second;
            } else {
                current = &found->second;
            }
        } else if (current != nullptr && !trim(line).empty()) {
            current->push_back(line);
        }
    }
}

std::vector<std::string> Index::match(const std::string& system, const std::string& gameName) const {
    auto found = std::find_if(systems.begin(), systems.end(), [&](auto& entry) { return entry.first == system; });
    if (found == systems.end()) return {};
    const auto& names = found->second;
    if (std::find(names.begin(), names.end(), gameName) != names.end()) return {gameName};
    std::string base = baseName(gameName);
    if (base.empty()) return {};
    auto gameRegions = regions(gameName);
    std::vector<std::pair<std::string, int>> scored;
    for (const auto& name : names) {
        if (baseName(name) == base) scored.emplace_back(name, score(gameRegions, regions(name)));
    }
    if (scored.empty()) return {};
    int best = std::max_element(scored.begin(), scored.end(), [](auto& a, auto& b) { return a.second < b.second; })->second;
    std::vector<std::string> result;
    for (const auto& [name, value] : scored) {
        if (value == best && result.size() < MAX_INDEX_FILES) result.push_back(name);
    }
    return result;
}

bool sameCheat(const Cheat& a, const Cheat& b) {
    return a.custom == b.custom && a.description == b.description && a.code == b.code;
}

namespace {

/** Cheats looked up by identity (see sameCheat). */
class CheatSet {
public:
    explicit CheatSet(const std::vector<Cheat>& cheats) {
        for (const auto& cheat : cheats) keys.insert(key(cheat));
    }
    bool contains(const Cheat& cheat) const { return keys.count(key(cheat)) > 0; }

private:
    static std::tuple<bool, std::string, std::string> key(const Cheat& cheat) {
        return {cheat.custom, cheat.description, cheat.code};
    }
    std::set<std::tuple<bool, std::string, std::string>> keys;
};

} // namespace

std::vector<Cheat> removeCheats(const std::vector<Cheat>& current, const std::vector<Cheat>& removed) {
    CheatSet removedSet(removed);
    std::vector<Cheat> result;
    for (const auto& cheat : current) {
        if (!removedSet.contains(cheat)) result.push_back(cheat);
    }
    return result;
}

std::vector<Cheat> editCheat(const std::vector<Cheat>& current, const Cheat& old, const Cheat& edited) {
    std::vector<Cheat> result;
    result.reserve(current.size());
    for (const auto& cheat : current) result.push_back(sameCheat(cheat, old) ? edited : cheat);
    return result;
}

std::vector<Cheat> setPinned(const std::vector<Cheat>& current, const std::vector<Cheat>& which, bool pinned) {
    CheatSet whichSet(which);
    std::vector<Cheat> result = current;
    for (auto& cheat : result) {
        if (whichSet.contains(cheat)) cheat.pinned = pinned;
    }
    return result;
}

bool coreAppliesCheats(const std::string& coreId) {
    static const char* const cores[] = {
        "FCEUMM", "SNES9X", "GAMBATTE", "MGBA", "MUPEN64_PLUS_NEXT", "MELONDS", "GENESIS_PLUS_GX",
        "PICODRIVE", "PCSX_REARMED", "PPSSPP", "MEDNAFEN_PCE_FAST", "MEDNAFEN_WSWAN",
    };
    return std::any_of(std::begin(cores), std::end(cores), [&](const char* core) { return coreId == core; });
}

namespace {

// The most a core's retro_cheat_set takes: bytes (a fixed buffer, with its terminating zero) or
// numbers (runs of hex digits, Mupen64Plus).
struct CheatLimit {
    size_t bytes = 0;
    size_t numbers = 0;
    /** N64 GameShark: some lines work on the line after them (see needsNextLine). */
    bool conditionals = false;
};

CheatLimit cheatLimit(const std::string& coreId) {
    if (coreId == "SNES9X" || coreId == "PICODRIVE" || coreId == "GENESIS_PLUS_GX" ||
        coreId == "MEDNAFEN_PCE_FAST") {
        return {.bytes = 255};
    }
    if (coreId == "FCEUMM") return {.bytes = 1023};
    if (coreId == "MUPEN64_PLUS_NEXT") return {.numbers = 254, .conditionals = true};
    return {};
}

size_t hexNumbers(const std::string& line) {
    size_t count = 0;
    bool inNumber = false;
    for (char c : line) {
        bool hex = isHexDigit(c);
        if (hex && !inNumber) count++;
        inNumber = hex;
    }
    return count;
}

// N64 GameShark: a conditional (D0-D3) or repeat (50) line works on the line after it. Other
// systems' codes may start the same way (a SNES Game Genie "DD62-3B1D") without meaning that.
bool needsNextLine(const std::string& line, const CheatLimit& limit) {
    if (!limit.conditionals) return false;
    auto text = trim(line);
    if (text.empty()) return false;
    char first = ascii::upper(text[0]);
    return first == 'D' || (text.size() > 1 && first == '5' && text[1] == '0');
}

void splitForLimit(const std::string& code, const CheatLimit& limit, std::vector<std::string>& out) {
    std::vector<std::string> lines;
    for (auto& line : split(code, '+')) {
        auto text = trim(line);
        if (!text.empty()) lines.push_back(text);
    }
    std::vector<std::string> piece;
    size_t size = 0;
    auto flush = [&](size_t count) {
        if (count == 0) return;
        std::string joined;
        for (size_t i = 0; i < count; i++) {
            if (i > 0) joined += CODE_SEPARATOR;
            joined += piece[i];
        }
        out.push_back(joined);
        piece.erase(piece.begin(), piece.begin() + static_cast<std::ptrdiff_t>(count));
        size = 0;
        for (size_t i = 0; i < piece.size(); i++) {
            size += limit.bytes > 0 ? piece[i].size() + (i > 0 ? 1 : 0) : hexNumbers(piece[i]);
        }
    };
    bool skipping = false; // leaving out the rest of a conditional chain, up to the line it works on
    for (const auto& line : lines) {
        if (skipping) {
            skipping = needsNextLine(line, limit);
            continue;
        }
        size_t lineSize = limit.bytes > 0 ? line.size() : hexNumbers(line);
        size_t max = limit.bytes > 0 ? limit.bytes : limit.numbers;
        if (lineSize > max) {
            // The core can't take it at all. Its conditions go too (they would work on the next
            // line instead), and so does the line it works on if it is a condition itself.
            size_t keep = piece.size();
            while (keep > 0 && needsNextLine(piece[keep - 1], limit)) keep--;
            if (keep < piece.size()) {
                flush(keep);
                piece.clear();
                size = 0;
            }
            skipping = needsNextLine(line, limit);
            continue;
        }
        size_t added = limit.bytes > 0 && !piece.empty() ? lineSize + 1 : lineSize;
        if (size + added > max) {
            // Cut after the last line that doesn't need the one after it.
            size_t cut = piece.size();
            while (cut > 0 && needsNextLine(piece[cut - 1], limit)) cut--;
            flush(cut);
            added = limit.bytes > 0 && !piece.empty() ? lineSize + 1 : lineSize;
            if (size + added > max) {
                // A conditional chain too long for the core: leave it out with the line it works
                // on (without its condition, that line would always apply).
                piece.clear();
                size = 0;
                skipping = needsNextLine(line, limit);
                continue;
            }
        }
        piece.push_back(line);
        size += added;
    }
    flush(piece.size());
}

} // namespace

std::vector<std::string> codesForCore(const std::string& coreId, const std::vector<std::string>& codes) {
    auto limit = cheatLimit(coreId);
    std::vector<std::string> out;
    for (const auto& code : codes) {
        if (trim(code).empty()) continue;
        if (limit.bytes == 0 && limit.numbers == 0) {
            out.push_back(code);
        } else {
            splitForLimit(code, limit, out);
        }
    }
    return out;
}

namespace fbneo {

namespace {

const std::string KEY_PREFIX = "fbneo-cheat-";

int numberBefore(const std::string& text, const std::string& separator) {
    auto at = text.find(separator);
    return toInt(trim(text.substr(0, at))).value_or(INT_MAX);
}

/** A line's "<keyword> \"...": the text in quotes after a keyword, ignoring case. */
std::optional<std::string> quotedAfter(const std::string& line, const std::string& keyword, bool needText) {
    size_t i = 0;
    while (i < line.size() && isSpace(line[i])) i++;
    if (files::lowercase(line.substr(i, keyword.size())) != keyword) return std::nullopt;
    i += keyword.size();
    while (i < line.size() && isSpace(line[i])) i++;
    if (i >= line.size() || line[i] != '"') return std::nullopt;
    if (!needText) return std::string();
    size_t close = line.find('"', i + 1);
    if (close == std::string::npos || close == i + 1) return std::nullopt;
    return line.substr(i + 1, close - i - 1);
}

}

std::vector<Option> parseOptions(const std::vector<Variable>& variables) {
    std::vector<Option> options;
    for (const auto& variable : variables) {
        if (!startsWith(variable.key, KEY_PREFIX)) continue;
        auto separator = variable.description.find("; ");
        if (separator == std::string::npos) continue;
        std::string name = variable.description.substr(0, separator);
        // ^\[Cheat]\[[^]]*]\s*
        if (startsWith(name, "[Cheat][")) {
            auto close = name.find(']', 8);
            if (close != std::string::npos) {
                size_t end = close + 1;
                while (end < name.size() && isSpace(name[end])) end++;
                name = name.substr(end);
            }
        }
        // The core lists its default first; every value starts with its number ("0 - Disabled").
        auto values = split(variable.description.substr(separator + 2), '|');
        std::stable_sort(values.begin(), values.end(), [](auto& a, auto& b) { return numberBefore(a, " - ") < numberBefore(b, " - "); });
        if (values.size() < 2) continue;
        options.push_back(Option{variable.key, trim(name), values});
    }
    std::stable_sort(options.begin(), options.end(), [](auto& a, auto& b) {
        return numberBefore(a.key.substr(KEY_PREFIX.size()), "-") < numberBefore(b.key.substr(KEY_PREFIX.size()), "-");
    });
    return options;
}

std::string label(const std::string& value) {
    auto at = value.find(" - ");
    return at == std::string::npos ? value : value.substr(at + 3);
}

std::vector<std::string> includes(const std::string& text) {
    std::vector<std::string> result;
    for (const auto& line : allLines(text)) {
        if (auto name = quotedAfter(line, "include", true)) result.push_back(*name);
    }
    return result;
}

bool looksLikeCheatFile(const std::string& text) {
    for (const auto& line : allLines(text)) {
        if (quotedAfter(line, "cheat", false) || quotedAfter(line, "include", false)) return true;
    }
    return false;
}

bool isValidName(const std::string& name) {
    if (trim(name).empty()) return false;
    return std::all_of(name.begin(), name.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    });
}

std::string romset(const std::string& fileName) {
    auto dot = fileName.rfind('.');
    std::string name = dot == std::string::npos ? fileName : fileName.substr(0, dot);
    return isValidName(name) ? name : std::string();
}

std::string archiveEntryName(const std::string& path) {
    if (path.find("/cheats/") == std::string::npos || !endsWith(path, ".ini") || endsWith(path, "/")) return {};
    std::string name = path.substr(path.rfind('/') + 1);
    return name.substr(0, name.size() - 4);
}

} // namespace fbneo

} // namespace lemuroid::cheats
