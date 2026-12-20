// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: a small JSON reader for the app's own data files.

#ifndef LEMUROID_SHARED_JSONREADER_H
#define LEMUROID_SHARED_JSONREADER_H

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace lemuroid::json {

struct Member;

/** A parsed JSON value. Numbers keep their text, so integers stay exact. */
struct Value {
    enum class Type { Null, Boolean, Number, String, Array, Object };

    Type type = Type::Null;
    bool boolean = false;
    std::string text; // a string's text, or a number as written
    std::vector<Value> items;
    std::vector<Member> members; // in file order

    bool isNull() const { return type == Type::Null; }
    const Value* member(const std::string& name) const;
    /** The number as an int, if it is one (no fraction or exponent, in range). */
    std::optional<int> asInt() const;
    std::optional<long long> asLong() const;
    std::optional<double> asDouble() const;
};

/** An object's member. (Not a std::pair: Value isn't complete inside itself, which only some standard libraries accept.) */
struct Member {
    std::string name;
    Value value;
};

/** Parses a whole JSON text; nothing if it isn't valid JSON. */
std::optional<Value> parse(const std::string& text);

} // namespace lemuroid::json

#endif //LEMUROID_SHARED_JSONREADER_H
