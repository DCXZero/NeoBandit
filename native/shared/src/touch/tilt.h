// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: TiltSensor.kt (after the platform's orientation angles), TiltConfiguration.kt.

#ifndef LEMUROID_SHARED_TILT_H
#define LEMUROID_SHARED_TILT_H

#include <optional>
#include <utility>
#include <vector>

/**
 * Tilting the device as a control: the device's resting position is measured first, then the tilt
 * from it (with a dead zone) becomes a direction from -1 to 1 on each axis. Reading the sensor and
 * working out the device's angles is up to each platform.
 */
namespace lemuroid::touch {

class TiltFilter {
public:
    TiltFilter();

    /** 0: the least sensitive (a 20° tilt for a full push) to 1: the most (2.5°). */
    void setSensitivity(float sensitivity);

    /** Measures the resting position again (the sensor stopped). */
    void reset();

    /**
     * The device's [pitch] and [roll] in radians (the platform's orientation angles 1 and 2, for the
     * screen's rotation): the tilt (x, y), or nothing while the resting position is being measured.
     */
    std::optional<std::pair<float, float>> onOrientation(float pitch, float roll);

private:
    float maxRotation_;
    float deadZone_;
    std::vector<std::pair<float, float>> restBuffer_;
    std::optional<std::pair<float, float>> rest_;
};

/** Tilt as a d-pad: each axis rounded to -1, 0 or 1 (y up is negative tilt). */
std::pair<int, int> tiltCross(float x, float y);
/** Tilt as a stick. */
std::pair<float, float> tiltAnalog(float x, float y);
/** Tilt as two buttons (left, right): tilted sideways, or both when tilted forward. */
std::pair<bool, bool> tiltButtons(float x, float y);

} // namespace lemuroid::touch

#endif //LEMUROID_SHARED_TILT_H
