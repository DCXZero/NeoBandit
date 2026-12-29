// SPDX-License-Identifier: GPL-3.0-or-later

#include "coreoptions.h"

#include <algorithm>
#include <string_view>
#include <utility>

#include "util/jsonreader.h"

namespace lemuroid::coreoptions {

namespace {

bool contains(const std::vector<std::string>& values, const std::string& value) {
    return std::find(values.begin(), values.end(), value) != values.end();
}

/** An insertion-ordered map, like Kotlin's: a key keeps its place when its value changes. */
void put(std::vector<CoreVariable>& map, const std::string& key, const std::string& value) {
    for (auto& variable : map) {
        if (variable.key == key) {
            variable.value = value;
            return;
        }
    }
    map.push_back({key, value});
}

const std::string* get(const std::vector<CoreVariable>& map, const std::string& key) {
    for (const auto& variable : map) {
        if (variable.key == key) return &variable.value;
    }
    return nullptr;
}

std::string prefix(const std::string& coreName) {
    return "cv_" + coreName + "_";
}

bool isSpace(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

std::string trim(const std::string& text) {
    size_t start = 0;
    size_t end = text.size();
    while (start < end && isSpace(text[start])) start++;
    while (end > start && isSpace(text[end - 1])) end--;
    return text.substr(start, end - start);
}

std::vector<std::string> split(const std::string& text, char separator) {
    std::vector<std::string> parts;
    size_t start = 0;
    while (true) {
        size_t end = text.find(separator, start);
        if (end == std::string::npos) {
            parts.push_back(text.substr(start));
            return parts;
        }
        parts.push_back(text.substr(start, end - start));
        start = end + 1;
    }
}

/** The shown consoles' configs of [coreId], in catalog order. */
std::vector<const catalog::SystemCoreConfig*> configsOf(const std::string& coreId) {
    std::vector<const catalog::SystemCoreConfig*> configs;
    for (const auto* system : catalog::visibleSystems()) {
        for (const auto& config : system->cores) {
            if (config.coreId == coreId) configs.push_back(&config);
        }
    }
    return configs;
}

} // namespace

std::string coreValue(const ExposedSetting& setting, const std::string& value, const std::string& resolution) {
    if (value != GENERAL || setting.resolutions.empty()) return value;
    const auto found = std::find(RESOLUTIONS.begin(), RESOLUTIONS.end(), resolution);
    const size_t step = found == RESOLUTIONS.end() ? 0 : size_t(found - RESOLUTIONS.begin());
    return setting.resolutions[std::min(step, setting.resolutions.size() - 1)];
}

std::string preferenceKey(const std::string& key, const std::string& coreName) {
    return prefix(coreName) + key;
}

std::string originalKey(const std::string& preferenceKey, const std::string& coreName) {
    std::string start = prefix(coreName);
    if (preferenceKey.compare(0, start.size(), start) != 0) return preferenceKey;
    return preferenceKey.substr(start.size());
}

bool isPerGame(const std::string& settingKey) {
    return settingKey.find(GAME) != std::string::npos;
}

bool matches(const std::string& settingKey, const std::string& coreKey) {
    size_t at = settingKey.find(GAME);
    if (at == std::string::npos) return coreKey == settingKey;
    std::string_view head(settingKey.data(), at);
    std::string_view tail(settingKey.data() + at + std::string_view(GAME).size());
    std::string_view key(coreKey);
    return key.size() > head.size() + tail.size() && key.starts_with(head) && key.ends_with(tail);
}

std::string resolveKey(const std::string& settingKey, const std::optional<std::string>& gameFileName) {
    if (!isPerGame(settingKey) || !gameFileName) return settingKey;
    size_t dot = gameFileName->rfind('.');
    std::string romset = dot == std::string::npos ? *gameFileName : gameFileName->substr(0, dot);
    std::string result;
    std::string_view rest(settingKey);
    std::string_view game(GAME);
    while (true) {
        size_t at = rest.find(game);
        if (at == std::string_view::npos) break;
        result.append(rest.substr(0, at));
        result.append(romset);
        rest.remove_prefix(at + game.size());
    }
    result.append(rest);
    return result;
}

std::optional<std::vector<std::string>> allowedValues(const ExposedSetting& setting) {
    if (!setting.values.empty()) {
        std::vector<std::string> keys;
        for (const auto& value : setting.values) keys.push_back(value.key);
        return keys;
    }
    return setting.offeredValues;
}

std::vector<CoreVariable> optionsForCore(
        const catalog::SystemCoreConfig& config,
        const std::vector<StoredValue>& stored,
        const std::optional<std::string>& gameFileName) {
    std::string coreName;
    if (const auto* core = catalog::findCore(config.coreId)) coreName = core->coreName;

    std::vector<CoreVariable> chosen;
    for (const auto& variable : config.defaultSettings) put(chosen, variable.key, variable.value);

    // The settings shown, by stored key (the last one wins, as in the menus).
    std::vector<std::pair<std::string, const ExposedSetting*>> settings;
    auto addSettings = [&](const std::vector<ExposedSetting>& list) {
        for (const auto& setting : list) {
            std::string key = preferenceKey(setting.key, coreName);
            auto found = std::find_if(settings.begin(), settings.end(), [&](const auto& it) { return it.first == key; });
            if (found != settings.end()) {
                found->second = &setting;
            } else {
                settings.emplace_back(key, &setting);
            }
        }
    };
    addSettings(config.exposedSettings);
    addSettings(config.exposedAdvancedSettings);

    std::vector<CoreVariable> custom;
    for (const auto& value : stored) {
        auto found = std::find_if(settings.begin(), settings.end(), [&](const auto& it) {
            return it.first == value.preferenceKey;
        });
        if (found == settings.end()) continue;
        // A value no longer offered (e.g. chosen before a cap) is dropped: the default applies.
        if (value.isText) {
            auto allowed = allowedValues(*found->second);
            if (allowed && !contains(*allowed, value.value)) continue;
        }
        put(custom, originalKey(value.preferenceKey, coreName), value.value);
    }
    for (const auto& variable : custom) put(chosen, variable.key, variable.value);

    const auto general = std::find_if(stored.begin(), stored.end(), [](const auto& it) { return it.preferenceKey == RESOLUTION; });
    const std::string resolution = general == stored.end() ? RESOLUTIONS.front() : general->value;
    for (const auto& [key, setting] : settings) {
        if (const std::string* value = get(chosen, setting->key)) put(chosen, setting->key, coreValue(*setting, *value, resolution));
    }

    std::vector<CoreVariable> linked;
    for (const auto& link : config.linkedSettings) {
        const std::string* value = get(chosen, link.when.key);
        if (value == nullptr || *value != link.when.value) continue;
        for (const auto& variable : link.set) put(linked, variable.key, variable.value);
    }
    for (const auto& variable : linked) put(chosen, variable.key, variable.value);

    std::vector<CoreVariable> result;
    for (const auto& variable : chosen) {
        std::string key = resolveKey(variable.key, gameFileName);
        if (isPerGame(key)) continue;
        result.push_back({key, variable.value});
    }
    return result;
}

std::vector<CoreVariable> lemuroidDefaults(const std::string& coreId, const std::optional<std::string>& preferredSystemId) {
    std::vector<CoreVariable> defaults;
    for (const auto* config : configsOf(coreId)) {
        for (const auto& variable : config->defaultSettings) put(defaults, variable.key, variable.value);
    }
    if (preferredSystemId) {
        if (const auto* system = catalog::findSystemById(*preferredSystemId)) {
            for (const auto& config : system->cores) {
                if (config.coreId != coreId) continue;
                for (const auto& variable : config.defaultSettings) put(defaults, variable.key, variable.value);
            }
        }
    }
    return defaults;
}

std::optional<VariableDescription> parseDescription(const std::string& description) {
    auto parts = split(description, ';');
    if (parts.size() < 2) return std::nullopt;
    return VariableDescription{
            .name = parts[0],
            .values = split(trim(parts[1]), '|'),
    };
}

std::vector<std::string> entryValues(const ExposedSetting& setting, const std::vector<std::string>& coreValues) {
    std::vector<std::string> keys;
    for (const auto& value : setting.values) keys.push_back(value.key);
    return entryValues(keys, setting.offeredValues, setting.appValues, coreValues);
}

std::vector<std::string> entryValues(
        const std::vector<std::string>& settingValues,
        const std::optional<std::vector<std::string>>& offeredValues,
        const std::vector<std::string>& appValues,
        const std::vector<std::string>& coreValues) {
    if (settingValues.empty()) return offeredValues ? *offeredValues : coreValues;
    std::vector<std::string> result;
    for (const auto& value : settingValues) {
        if (contains(coreValues, value) || contains(appValues, value)) result.push_back(value);
    }
    return result;
}

std::string defaultValue(
        const std::vector<std::string>& entryValues,
        const std::optional<std::string>& lemuroidDefault,
        const std::optional<std::string>& coreDefault,
        const std::string& current) {
    if (lemuroidDefault && contains(entryValues, *lemuroidDefault)) return *lemuroidDefault;
    if (coreDefault && contains(entryValues, *coreDefault)) return *coreDefault;
    if (!entryValues.empty()) return entryValues.front();
    return current;
}

int currentIndex(const std::vector<std::string>& entryValues, const std::string& current) {
    auto found = std::find(entryValues.begin(), entryValues.end(), current);
    return found == entryValues.end() ? 0 : static_cast<int>(found - entryValues.begin());
}

bool isSwitch(const std::vector<std::string>& entryValues) {
    bool enabled = false;
    bool disabled = false;
    for (const auto& value : entryValues) {
        if (value == "enabled") {
            enabled = true;
        } else if (value == "disabled") {
            disabled = true;
        } else {
            return false;
        }
    }
    return enabled && disabled;
}

std::vector<SnapshotOption> snapshotOptions(const std::string& coreId, const std::string& snapshotJson) {
    std::vector<SnapshotOption> result;
    auto json = json::parse(snapshotJson);
    if (!json) return result;
    const auto* options = json->member(coreId);
    if (options == nullptr || options->type != json::Value::Type::Object) return result;

    auto configs = configsOf(coreId);
    std::vector<CoreVariable> overrides;
    for (const auto* config : configs) {
        for (const auto& variable : config->defaultSettings) put(overrides, variable.key, variable.value);
    }

    std::vector<std::string> seen;
    for (const auto* config : configs) {
        for (const auto* list : {&config->exposedSettings, &config->exposedAdvancedSettings}) {
            for (const auto& setting : *list) {
                if (contains(seen, setting.key)) continue;
                seen.push_back(setting.key);

                const auto* option = options->member(setting.key);
                if (option == nullptr || option->type != json::Value::Type::Object) continue;
                const auto* values = option->member("values");
                const auto* coreDefault = option->member("default");
                if (values == nullptr || values->type != json::Value::Type::Array) continue;
                if (coreDefault == nullptr || coreDefault->type != json::Value::Type::String) continue;

                SnapshotOption snapshot{.key = setting.key, .current = coreDefault->text, .coreDefault = coreDefault->text, .values = {}};
                for (const auto& value : values->items) {
                    if (value.type == json::Value::Type::String) snapshot.values.push_back(value.text);
                }
                const std::string* lemuroid = get(overrides, setting.key);
                if (lemuroid != nullptr && contains(snapshot.values, *lemuroid)) snapshot.current = *lemuroid;
                result.push_back(std::move(snapshot));
            }
        }
    }
    return result;
}

std::string dsUsername(const std::string& value) {
    std::string text = trim(value);
    int units = 0;
    size_t i = 0;
    while (i < text.size()) {
        auto lead = static_cast<unsigned char>(text[i]);
        size_t length = lead < 0x80 ? 1 : lead >> 5 == 0x6 ? 2 : lead >> 4 == 0xE ? 3 : lead >> 3 == 0x1E ? 4 : 1;
        int needed = length == 4 ? 2 : 1;
        if (units + needed > DS_USERNAME_MAX_LENGTH || i + length > text.size()) break;
        units += needed;
        i += length;
    }
    return text.substr(0, i);
}

} // namespace lemuroid::coreoptions
