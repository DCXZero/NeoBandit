// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit: checks of fast-forward's sound: shorter, with the same pitch and no clicks.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "timestretch.h"

using libretrodroid::TimeStretch;

namespace {

int failures = 0;

void check(bool ok, const char* what, int rate, double speed, size_t block, double got) {
    if (ok) return;
    std::printf("%d Hz, x%g, %zu frames at a time: %s (%g)\n", rate, speed, block, what, got);
    failures++;
}

/** Two notes, as in a game's music. */
std::vector<int16_t> notes(int rate, double seconds) {
    std::vector<int16_t> sound;
    for (int i = 0; i < int(rate * seconds); i++) {
        const double t = double(i) / rate;
        const auto value = int16_t(9000 * std::sin(2 * M_PI * 440 * t) + 4000 * std::sin(2 * M_PI * 660 * t));
        sound.insert(sound.end(), {value, int16_t(-value)});
    }
    return sound;
}

/** How much of [note] there is, in the left side. */
double amountOf(const std::vector<int16_t>& sound, int rate, double note) {
    double a = 0, b = 0;
    const size_t frames = sound.size() / 2;
    for (size_t i = 0; i < frames; i++) {
        const double at = 2 * M_PI * note * double(i) / rate;
        a += sound[i * 2] * std::cos(at);
        b += sound[i * 2] * std::sin(at);
    }
    return std::hypot(a, b) * 2 / double(frames);
}

int steepest(const std::vector<int16_t>& sound) {
    int most = 0;
    for (size_t i = 2; i < sound.size(); i += 2) most = std::max(most, std::abs(sound[i] - sound[i - 2]));
    return most;
}

} // namespace

int main() {
    for (const int rate : {22050, 32040, 48000, 65238}) for (const double speed : {1.0, 1.5, 2.0, 4.0, 8.0}) for (const size_t block : {size_t(1), size_t(533), size_t(5000)}) {
        const auto sound = notes(rate, 4);
        TimeStretch stretch(rate);
        std::vector<int16_t> output;
        const size_t frames = sound.size() / 2, end = frames * 3 / 4;
        size_t at = 0;
        for (; at + block <= end; at += block) stretch.process(&sound[at * 2], block, speed, output);
        const double length = double(output.size() / 2) * speed / double(at);
        check(std::abs(length - 1) < 0.06, "length", rate, speed, block, length);
        // The pitch: the same notes, and not the ones it would have by playing faster.
        const double note = amountOf(output, rate, 440);
        // Joints move its phase: a part of the sound at a time.
        double most = 0;
        const size_t part = size_t(rate) / 20 * 2;
        for (size_t i = 0; i + part <= output.size(); i += part) most += amountOf({output.begin() + ptrdiff_t(i), output.begin() + ptrdiff_t(i + part)}, rate, 440) * double(part) / double(output.size());
        check(std::max(note, most) > 6500, "the note", rate, speed, block, most);
        if (speed > 1) check(amountOf(output, rate, 440 * speed) < 1500 || speed == 1.5, "a higher note", rate, speed, block, amountOf(output, rate, 440 * speed));
        const size_t before = output.size();
        for (; at + block <= frames; at += block) stretch.finish(&sound[at * 2], block, output);
        check(!stretch.active(), "still going", rate, speed, block, 0);
        check(output.size() > before && std::equal(output.end() - 2 * ptrdiff_t(block), output.end(), &sound[(at - block) * 2]), "the end isn't as it was", rate, speed, block, 0);
        check(steepest(output) < steepest(sound) * 1.5, "a click", rate, speed, block, double(steepest(output)) / steepest(sound));
    }
    std::printf(failures == 0 ? "Time stretch: all fine\n" : "Time stretch: %d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
