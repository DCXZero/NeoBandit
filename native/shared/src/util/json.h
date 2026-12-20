// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: a minimal JSON writer.

#ifndef LEMUROID_SHARED_JSON_H
#define LEMUROID_SHARED_JSON_H

#include <optional>
#include <string>
#include <vector>

namespace lemuroid::json {

/** Builds JSON text. Commas are added automatically between values. */
class Writer {
public:
    Writer& beginObject() { value(); out += '{'; first = true; return *this; }
    Writer& endObject() { out += '}'; first = false; return *this; }
    Writer& beginArray() { value(); out += '['; first = true; return *this; }
    Writer& endArray() { out += ']'; first = false; return *this; }

    Writer& key(const std::string& name) { value(); appendString(name); out += ':'; first = true; return *this; }

    Writer& string(const std::string& text) { value(); appendString(text); return *this; }
    Writer& string(const std::optional<std::string>& text) { return text ? string(*text) : null(); }
    Writer& boolean(bool flag) { value(); out += flag ? "true" : "false"; return *this; }
    Writer& number(long long number) { value(); out += std::to_string(number); return *this; }
    Writer& number(double number);
    /** A float written with its own precision (0.2f is "0.2", not "0.200000003"). */
    Writer& number(float number);
    Writer& null() { value(); out += "null"; return *this; }

    Writer& strings(const std::vector<std::string>& texts) {
        beginArray();
        for (const auto& text : texts) string(text);
        return endArray();
    }

    const std::string& str() const { return out; }

private:
    void value() { if (!first) out += ','; first = false; }
    void appendString(const std::string& text);

    std::string out;
    bool first = true;
};

} // namespace lemuroid::json

#endif //LEMUROID_SHARED_JSON_H
