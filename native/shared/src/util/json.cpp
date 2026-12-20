// SPDX-License-Identifier: GPL-3.0-or-later

#include "json.h"

#include "numbers.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace lemuroid::json {

Writer& Writer::number(double number) {
    value();
    if (!std::isfinite(number)) { out += "null"; return *this; }
    out += numbers::format(number, 9);
    return *this;
}

Writer& Writer::number(float number) {
    value();
    if (!std::isfinite(number)) { out += "null"; return *this; }
    // The shortest text that reads back as the same float.
    out += numbers::shortestFloat(number, 6);
    return *this;
}

void Writer::appendString(const std::string& text) {
    out += '"';
    for (char c : text) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buffer[8];
                    std::snprintf(buffer, sizeof(buffer), "\\u%04x", c);
                    out += buffer;
                } else {
                    out += c;
                }
        }
    }
    out += '"';
}

} // namespace lemuroid::json
