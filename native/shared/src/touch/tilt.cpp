// SPDX-License-Identifier: GPL-3.0-or-later

#include "tilt.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace lemuroid::touch {

namespace {

constexpr size_t MEASUREMENTS_BUFFER_SIZE = 5;
constexpr float PI = std::numbers::pi_v<float>;
const float MAX_MAX_ROTATION = static_cast<float>(20.0 * std::numbers::pi / 180.0);
const float MIN_MAX_ROTATION = static_cast<float>(2.5 * std::numbers::pi / 180.0);

/** The angle's representation closest to 0 among x, x + offset and x - offset. */
float bestAngle(float x, float offset) {
    float best = x;
    for (float candidate : {x + offset, x - offset}) {
        if (std::abs(candidate) < std::abs(best)) best = candidate;
    }
    return best;
}

float applyDeadZone(float x, float deadZone) {
    if (std::abs(x) < deadZone) return 0;
    return x - (x > 0 ? 1.0f : x < 0 ? -1.0f : 0.0f) * deadZone;
}

float clamp(float x) {
    return std::max(std::min(x, 1.0f), -1.0f);
}

/** Kotlin's roundToInt (Math.round): halves go up. */
int round(float x) {
    return static_cast<int>(std::floor(static_cast<double>(x) + 0.5));
}

} // namespace

TiltFilter::TiltFilter() : maxRotation_(MAX_MAX_ROTATION), deadZone_(0.1f * MAX_MAX_ROTATION) {
    setSensitivity(0.5f);
}

void TiltFilter::setSensitivity(float sensitivity) {
    maxRotation_ = MAX_MAX_ROTATION * (1.0f - sensitivity) + MIN_MAX_ROTATION * sensitivity;
    deadZone_ = maxRotation_ * 0.1f;
}

void TiltFilter::reset() {
    rest_.reset();
    restBuffer_.clear();
}

std::optional<std::pair<float, float>> TiltFilter::onOrientation(float pitch, float roll) {
    float xRotation = bestAngle(pitch, PI);
    float yRotation = bestAngle(roll, PI);

    if (!rest_) {
        if (restBuffer_.size() < MEASUREMENTS_BUFFER_SIZE) {
            restBuffer_.emplace_back(yRotation, xRotation);
            return std::nullopt;
        }
        // The first measurement is skipped (the sensor settles).
        float sumY = 0;
        float sumX = 0;
        for (size_t i = 1; i < restBuffer_.size(); i++) {
            sumY += restBuffer_[i].first;
            sumX += restBuffer_[i].second;
        }
        auto count = static_cast<float>(restBuffer_.size() - 1);
        rest_ = std::pair<float, float>{sumY / count, sumX / count};
        return std::nullopt;
    }
    float x = clamp(applyDeadZone(yRotation - rest_->first, deadZone_) / maxRotation_);
    float y = clamp(-applyDeadZone(xRotation - rest_->second, deadZone_) / maxRotation_);
    return std::pair<float, float>{x, y};
}

std::pair<int, int> tiltCross(float x, float y) {
    return {round(x), round(-y)};
}

std::pair<float, float> tiltAnalog(float x, float y) {
    return {x, -y};
}

std::pair<bool, bool> tiltButtons(float x, float y) {
    bool left = x < -0.75f;
    bool right = x > 0.75f;
    bool both = !left && !right && y < -0.9f;
    return {left || both, right || both};
}

} // namespace lemuroid::touch
