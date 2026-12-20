// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: numbers as text with a '.' decimal point, whatever the C locale is (a desktop app's
// toolkit may set it from the system, where it can be ',').
#pragma once

#include <string>

namespace lemuroid::numbers {

/** [value] with %.<precision>g, always with '.'. */
std::string format(double value, int precision);

/** The shortest text (from [minPrecision] digits up) that reads back as the same float. */
std::string shortestFloat(float value, int minPrecision = 1);

/** A number written with '.', like strtod in the "C" locale (0 if it isn't one). */
double parseDouble(const std::string& text);

float parseFloat(const std::string& text);

} // namespace lemuroid::numbers
