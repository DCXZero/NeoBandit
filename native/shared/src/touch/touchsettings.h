// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S: TouchControllerSettingsManager.kt.

#ifndef LEMUROID_SHARED_TOUCHSETTINGS_H
#define LEMUROID_SHARED_TOUCHSETTINGS_H

#include <optional>
#include <string>

/**
 * The user's placement of a touch controller (per controller and screen orientation): its size,
 * rotation, margins and opacity.
 */
namespace lemuroid::touch {

inline constexpr float DEFAULT_SCALE = 0.5f;
inline constexpr float DEFAULT_ROTATION = 0.0f;
inline constexpr float DEFAULT_MARGIN_X = 0.0f;
inline constexpr float DEFAULT_MARGIN_Y = 0.0f;
/** The skin's own see-through look. */
inline constexpr float DEFAULT_OPACITY = 1.0f;
/** The controls can fade, but never disappear. */
inline constexpr float MIN_OPACITY = 0.1f;

/** rotation 1 turns the dials by MAX_ROTATION degrees. */
inline constexpr float MAX_ROTATION = 45.0f;
/** scale 0 and 1 size the controls MIN_SCALE and MAX_SCALE times. */
inline constexpr float MIN_SCALE = 0.75f;
inline constexpr float MAX_SCALE = 1.5f;
/** margin 1 is MAX_MARGINS density-independent pixels. */
inline constexpr float MAX_MARGINS = 96.0f;

enum class Orientation { Portrait = 0, Landscape = 1 };

struct Settings {
    float scale = DEFAULT_SCALE;
    float rotation = DEFAULT_ROTATION;
    float marginX = DEFAULT_MARGIN_X;
    float marginY = DEFAULT_MARGIN_Y;
    float opacity = DEFAULT_OPACITY;

    bool operator==(const Settings&) const = default;
};

/** Where the settings of [controllerId] (e.g. "GENESIS_6") in [orientation] are stored. */
std::string preferenceKey(const std::string& controllerId, Orientation orientation);

/** The settings before the user changes them: margins clear of the screen's insets (in dp). */
Settings defaultSettings(float leftInsetDp, float rightInsetDp, float bottomInsetDp);

/** Stored as JSON; values at their defaults are left out. */
std::string encode(const Settings& settings);
/** The stored settings; nothing if damaged (unknown keys are ignored). */
std::optional<Settings> decode(const std::string& json);

} // namespace lemuroid::touch

#endif //LEMUROID_SHARED_TOUCHSETTINGS_H
