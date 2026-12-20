// SPDX-License-Identifier: GPL-3.0-or-later

#include "touchsettings.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "util/jsonreader.h"

namespace lemuroid::touch {

namespace {

/** The shortest text that reads back as [value]. */
std::string number(float value) {
    char text[32];
    for (int precision = 1; precision <= 9; precision++) {
        std::snprintf(text, sizeof(text), "%.*g", precision, static_cast<double>(value));
        if (std::strtof(text, nullptr) == value) break;
    }
    return text;
}

} // namespace

std::string preferenceKey(const std::string& controllerId, Orientation orientation) {
    return "touch_controller_settings_" + controllerId + "_" + std::to_string(static_cast<int>(orientation));
}

Settings defaultSettings(float leftInsetDp, float rightInsetDp, float bottomInsetDp) {
    return Settings{
            .scale = DEFAULT_SCALE,
            .rotation = DEFAULT_ROTATION,
            .marginX = std::max(leftInsetDp, rightInsetDp) / MAX_MARGINS,
            .marginY = bottomInsetDp / MAX_MARGINS,
    };
}

std::string encode(const Settings& settings) {
    std::string json = "{";
    auto field = [&](const char* name, float value, float defaultValue) {
        if (value == defaultValue) return;
        if (json.size() > 1) json += ',';
        json += '"';
        json += name;
        json += "\":";
        json += number(value);
    };
    field("scale", settings.scale, DEFAULT_SCALE);
    field("rotation", settings.rotation, DEFAULT_ROTATION);
    field("marginX", settings.marginX, DEFAULT_MARGIN_X);
    field("marginY", settings.marginY, DEFAULT_MARGIN_Y);
    return json + "}";
}

std::optional<Settings> decode(const std::string& text) {
    auto json = json::parse(text);
    if (!json || json->type != json::Value::Type::Object) return std::nullopt;
    Settings settings;
    for (const auto& [name, value] : json->members) {
        float* target = name == "scale"      ? &settings.scale
                        : name == "rotation" ? &settings.rotation
                        : name == "marginX"  ? &settings.marginX
                        : name == "marginY"  ? &settings.marginY
                                             : nullptr;
        if (target == nullptr) continue;
        if (value.type != json::Value::Type::Number) return std::nullopt;
        auto number = value.asDouble();
        if (!number) return std::nullopt;
        *target = static_cast<float>(*number);
    }
    return settings;
}

} // namespace lemuroid::touch
