// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "loading.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>

namespace lemuroid::loading {

namespace {

/** The light goes to the other side this often. */
constexpr double EACH = 0.6;
/** How long it is at the sides, and how much longer in the middle. */
constexpr float SHORT = 0.14f, GROWS = 0.42f;

struct Look {
    /** Until when it looks there, and when it's looking somewhere else. */
    double until, next;
    float headX, headY, eyesX, eyesY, turn;
};

constexpr double ROUND = 4.4;
constexpr Look LOOKS[] = {
    {0.40, 0.85, 0, 0, 0, 0, 0},
    {1.40, 1.80, -0.025f, 0, -0.029f, 0.004f, -4},
    {2.45, 2.90, 0.025f, 0, 0.029f, 0.004f, 4},
    {3.40, 3.90, 0, -0.013f, 0.015f, -0.017f, 1},
    {ROUND, ROUND, 0, 0, 0, 0, 0},
};
/** The middle of each, and how long half of it takes. */
constexpr double BLINKS[] = {2.15, 4.27}, BLINK = 0.13;

} // namespace

Glow glow(int index, bool onLight) {
    constexpr float MOST = 0.14f, MOST_ON_LIGHT = 0.1f;
    return {GLOW_FAR * std::pow(float(index + 1) / GLOWS, 1.4f), (onLight ? MOST_ON_LIGHT : MOST) * std::pow(1 - float(index) / GLOWS, 1.7f)};
}

Moment at(double seconds) {
    Moment now;
    // One wave: it only slows down to turn at the sides.
    const double wave = std::fmod(seconds, 2 * EACH) / EACH * std::numbers::pi;
    const float place = float(1 - std::cos(wave)) / 2, middle = SHORT / 2 + (1 - SHORT) * place;
    const float length = SHORT + GROWS * float(std::sin(wave) * std::sin(wave));
    now.left = std::max(0.0f, middle - length / 2);
    now.right = std::min(1.0f, middle + length / 2);

    const double inRound = std::fmod(seconds, ROUND);
    for (int i = 0; i + 1 < int(std::size(LOOKS)); i++) {
        const auto &from = LOOKS[i], &to = LOOKS[i + 1];
        if (inRound > to.until) continue;
        const float along = std::clamp(float((inRound - from.until) / (from.next - from.until)), 0.0f, 1.0f), part = along * along * (3 - 2 * along);
        const auto between = [part](float a, float b) { return a + (b - a) * part; };
        now.headX = between(from.headX, to.headX);
        now.headY = between(from.headY, to.headY);
        now.eyesX = between(from.eyesX, to.eyesX);
        now.eyesY = between(from.eyesY, to.eyesY);
        now.turn = between(from.turn, to.turn);
        break;
    }
    for (const double blink : BLINKS) now.eyesOpen = std::min(now.eyesOpen, std::max(0.08f, float(std::abs(inRound - blink) / BLINK)));
    return now;
}

} // namespace lemuroid::loading
