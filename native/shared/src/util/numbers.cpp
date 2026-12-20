// SPDX-License-Identifier: GPL-3.0-or-later

#include "numbers.h"

#include <clocale>
#include <cstdio>
#include <cstdlib>

namespace lemuroid::numbers {

namespace {

char localePoint() {
    const char* point = std::localeconv()->decimal_point;
    return point != nullptr && point[0] != '\0' ? point[0] : '.';
}

} // namespace

std::string format(double value, int precision) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.*g", precision, value);
    std::string text = buffer;
    char point = localePoint();
    if (point != '.') {
        for (char& c : text) {
            if (c == point) c = '.';
        }
    }
    return text;
}

std::string shortestFloat(float value, int minPrecision) {
    std::string text;
    for (int precision = minPrecision; precision <= 9; precision++) {
        text = format(static_cast<double>(value), precision);
        if (parseFloat(text) == value) break;
    }
    return text;
}

double parseDouble(const std::string& text) {
    char point = localePoint();
    if (point == '.') return std::strtod(text.c_str(), nullptr);
    std::string local = text;
    for (char& c : local) {
        if (c == '.') c = point;
    }
    return std::strtod(local.c_str(), nullptr);
}

float parseFloat(const std::string& text) {
    char point = localePoint();
    if (point == '.') return std::strtof(text.c_str(), nullptr);
    std::string local = text;
    for (char& c : local) {
        if (c == '.') c = point;
    }
    return std::strtof(local.c_str(), nullptr);
}

} // namespace lemuroid::numbers
