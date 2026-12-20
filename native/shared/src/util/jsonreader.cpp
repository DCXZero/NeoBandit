// SPDX-License-Identifier: GPL-3.0-or-later

#include "jsonreader.h"

#include "numbers.h"

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <limits>

namespace lemuroid::json {

namespace {

class Parser {
public:
    explicit Parser(const std::string& source) : text(source) {}

    std::optional<Value> document() {
        Value result;
        if (!value(result, 0)) return std::nullopt;
        skipSpaces();
        if (position != text.size()) return std::nullopt;
        return result;
    }

private:
    static constexpr int MAX_DEPTH = 64;

    const std::string& text;
    size_t position = 0;

    void skipSpaces() {
        while (position < text.size() && (text[position] == ' ' || text[position] == '\t' ||
                                          text[position] == '\n' || text[position] == '\r')) {
            position++;
        }
    }

    bool consume(char c) {
        skipSpaces();
        if (position < text.size() && text[position] == c) {
            position++;
            return true;
        }
        return false;
    }

    bool literal(const char* word) {
        size_t length = std::char_traits<char>::length(word);
        if (text.compare(position, length, word) != 0) return false;
        position += length;
        return true;
    }

    bool value(Value& out, int depth) {
        if (depth > MAX_DEPTH) return false;
        skipSpaces();
        if (position >= text.size()) return false;
        char c = text[position];
        if (c == '{') return object(out, depth);
        if (c == '[') return array(out, depth);
        if (c == '"') {
            out.type = Value::Type::String;
            return string(out.text);
        }
        if (literal("true")) {
            out.type = Value::Type::Boolean;
            out.boolean = true;
            return true;
        }
        if (literal("false")) {
            out.type = Value::Type::Boolean;
            return true;
        }
        if (literal("null")) {
            out.type = Value::Type::Null;
            return true;
        }
        return number(out);
    }

    bool object(Value& out, int depth) {
        out.type = Value::Type::Object;
        position++; // {
        if (consume('}')) return true;
        do {
            skipSpaces();
            std::string name;
            if (position >= text.size() || text[position] != '"' || !string(name)) return false;
            if (!consume(':')) return false;
            Value member;
            if (!value(member, depth + 1)) return false;
            out.members.push_back(Member{std::move(name), std::move(member)});
        } while (consume(','));
        return consume('}');
    }

    bool array(Value& out, int depth) {
        out.type = Value::Type::Array;
        position++; // [
        if (consume(']')) return true;
        do {
            Value item;
            if (!value(item, depth + 1)) return false;
            out.items.push_back(std::move(item));
        } while (consume(','));
        return consume(']');
    }

    static void appendUtf8(std::string& out, uint32_t codePoint) {
        if (codePoint < 0x80) {
            out += static_cast<char>(codePoint);
        } else if (codePoint < 0x800) {
            out += static_cast<char>(0xC0 | (codePoint >> 6));
            out += static_cast<char>(0x80 | (codePoint & 0x3F));
        } else if (codePoint < 0x10000) {
            out += static_cast<char>(0xE0 | (codePoint >> 12));
            out += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (codePoint & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (codePoint >> 18));
            out += static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (codePoint & 0x3F));
        }
    }

    bool hex4(uint32_t& out) {
        if (position + 4 > text.size()) return false;
        out = 0;
        for (int i = 0; i < 4; i++) {
            char c = text[position++];
            out <<= 4;
            if (c >= '0' && c <= '9') out |= c - '0';
            else if (c >= 'a' && c <= 'f') out |= c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') out |= c - 'A' + 10;
            else return false;
        }
        return true;
    }

    bool string(std::string& out) {
        position++; // "
        while (position < text.size()) {
            char c = text[position++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) return false;
            if (c != '\\') {
                out += c;
                continue;
            }
            if (position >= text.size()) return false;
            char escape = text[position++];
            switch (escape) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    uint32_t codePoint;
                    if (!hex4(codePoint)) return false;
                    if (codePoint >= 0xD800 && codePoint < 0xDC00) {
                        uint32_t low;
                        if (!literal("\\u") || !hex4(low) || low < 0xDC00 || low >= 0xE000) return false;
                        codePoint = 0x10000 + ((codePoint - 0xD800) << 10) + (low - 0xDC00);
                    } else if (codePoint >= 0xDC00 && codePoint < 0xE000) {
                        return false;
                    }
                    appendUtf8(out, codePoint);
                    break;
                }
                default: return false;
            }
        }
        return false;
    }

    bool number(Value& out) {
        size_t start = position;
        if (position < text.size() && text[position] == '-') position++;
        auto digits = [&] {
            size_t from = position;
            while (position < text.size() && text[position] >= '0' && text[position] <= '9') position++;
            return position > from;
        };
        if (position < text.size() && text[position] == '0') {
            position++;
        } else if (!digits()) {
            return false;
        }
        if (position < text.size() && text[position] == '.') {
            position++;
            if (!digits()) return false;
        }
        if (position < text.size() && (text[position] == 'e' || text[position] == 'E')) {
            position++;
            if (position < text.size() && (text[position] == '+' || text[position] == '-')) position++;
            if (!digits()) return false;
        }
        out.type = Value::Type::Number;
        out.text = text.substr(start, position - start);
        return true;
    }
};

} // namespace

const Value* Value::member(const std::string& name) const {
    for (const auto& [key, value] : members) {
        if (key == name) return &value;
    }
    return nullptr;
}

std::optional<long long> Value::asLong() const {
    if (type != Type::Number || text.find_first_of(".eE") != std::string::npos) return std::nullopt;
    errno = 0;
    char* end = nullptr;
    long long result = std::strtoll(text.c_str(), &end, 10);
    if (errno != 0 || *end != '\0') return std::nullopt;
    return result;
}

std::optional<int> Value::asInt() const {
    auto value = asLong();
    if (!value || *value < std::numeric_limits<int>::min() || *value > std::numeric_limits<int>::max()) return std::nullopt;
    return static_cast<int>(*value);
}

std::optional<double> Value::asDouble() const {
    if (type != Type::Number) return std::nullopt;
    return numbers::parseDouble(text);
}

std::optional<Value> parse(const std::string& text) {
    return Parser(text).document();
}

} // namespace lemuroid::json
