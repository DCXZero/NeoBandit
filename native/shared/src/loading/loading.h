// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <cstdint>

/**
 * The loading animation, the same in every UI, which only draws it: the raccoon looks around, over a glass bar
 * with a light that flows from side to side, longer on its way, and spills out of it. In small places, only the bar.
 */
namespace lemuroid::loading {

/** Sizes of its parts, for a head this wide: 1. The bar is as wide. */
constexpr float HEAD_HIGH = 460.0f / 520, GAP = 0.17f, BAR_HIGH = 0.09f, HIGH = HEAD_HIGH + GAP + BAR_HIGH;
/** The eyes, which its picture doesn't have: the middle of each from its top left corner, and half their size. */
constexpr float LEFT_EYE = 182.0f / 520, RIGHT_EYE = 337.0f / 520, EYE_TOP = 286.0f / 520, EYE_WIDE = 20.5f / 520, EYE_HIGH = 21.5f / 520;
/** What the head turns around. */
constexpr float TURN_X = 0.5f, TURN_Y = HEAD_HIGH * 0.7f;

/** The light's color goes from the first, at the bar's left, to the last. They don't move with it. */
constexpr uint32_t CYAN = 0x22d3ee, CYAN_ON_LIGHT = 0x06b6d4, PURPLE = 0xd946ef;

/** Its glow: the light's own shape again, each time bigger and fainter. */
constexpr int GLOWS = 14;
/** How far the biggest is, for a bar this high: 1. */
constexpr float GLOW_FAR = 3;
struct Glow {
    /** How far around the light, for a bar this high: 1. */
    float away, opacity;
};
/** [index]: from 0, the nearest one. */
Glow glow(int index, bool onLight);

struct Moment {
    /** The light's ends, from 0 to 1 along the bar. */
    float left = 0, right = 0;
    /** How much the head has moved, and its eyes in it, for a head this wide: 1. */
    float headX = 0, headY = 0, eyesX = 0, eyesY = 0;
    /** The head's, in degrees. */
    float turn = 0;
    /** From 0 to 1. */
    float eyesOpen = 1;
};

Moment at(double seconds);

} // namespace lemuroid::loading
