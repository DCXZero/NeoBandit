// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit: CoreVariablesManager.kt, ExposedSetting.kt, CoreOption.kt, LemuroidCoreOption.kt,
// CoreOptionsCache.kt (snapshot), CoreOptionsPreferenceHelper.kt, DSUsername.kt.

#ifndef LEMUROID_SHARED_COREOPTIONS_H
#define LEMUROID_SHARED_COREOPTIONS_H

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "catalog/catalog.h"

/**
 * Core options (libretro "variables"): the values a game starts with (the catalog's defaults, then
 * the user's choices, then linked settings), the keys they're stored under, and the rules of the
 * settings menus. Storing the choices is up to each platform.
 */
namespace lemuroid::coreoptions {

using catalog::CoreVariable;
using catalog::ExposedSetting;

/** Replaced in a setting's key by the game's file name without extension (FBNeo's DIP switches). */
inline constexpr const char* GAME = "{game}";
/** The DS's and 3DS's screens layout value that follows the screen's orientation. */
inline constexpr const char* SCREENS_LAYOUT_AUTO = "auto";

/** The value of a system's internal resolution that follows the app's setting for all of them. */
inline constexpr const char* GENERAL = "general";
/** Where that setting is stored, and among the stored choices of optionsForCore(). */
inline constexpr const char* RESOLUTION = "resolution";
/** Its values; the first one is the default. */
inline constexpr std::array<const char*, 4> RESOLUTIONS = {"native", "480p", "720p", "1080p"};
/** What the core is told for [value] of [setting]: itself, or with GENERAL its step for [resolution]. */
std::string coreValue(const ExposedSetting& setting, const std::string& value, const std::string& resolution);

/** "cv_<core>_<key>": where the user's choice for [key] is stored (per core, shared by its consoles). */
std::string preferenceKey(const std::string& key, const std::string& coreName);
/** The setting key of [preferenceKey]; [preferenceKey] unchanged if it isn't one of [coreName]'s. */
std::string originalKey(const std::string& preferenceKey, const std::string& coreName);

/** Whether [settingKey] is named after the game ({game}). */
bool isPerGame(const std::string& settingKey);
/** Whether the core option [coreKey] is the setting [settingKey]. */
bool matches(const std::string& settingKey, const std::string& coreKey);
/** [settingKey] for the game whose file is [gameFileName]; unchanged without a game. */
std::string resolveKey(const std::string& settingKey, const std::optional<std::string>& gameFileName);

/** The values [setting] lets the user choose, or nothing when it offers all the core's. */
std::optional<std::vector<std::string>> allowedValues(const ExposedSetting& setting);

/** A stored choice: its preference key and value. A switch's (boolean) value is "enabled"/"disabled". */
struct StoredValue {
    std::string preferenceKey;
    std::string value;
    /** Stored as a list choice (text), rather than a switch. */
    bool isText = true;
};

/**
 * The options a game starts with: the catalog's defaults, then the user's choices ([stored], in
 * order; values no longer offered are dropped), then the settings linked to the chosen values. Per-game
 * keys get the game's name, and are left out without a game.
 */
std::vector<CoreVariable> optionsForCore(
        const catalog::SystemCoreConfig& config,
        const std::vector<StoredValue>& stored,
        const std::optional<std::string>& gameFileName);

/**
 * The values NeoBandit sets for [coreId]'s options over the core's own defaults: those of every
 * (shown) console using the core, the [preferredSystemId]'s last (so they win).
 */
std::vector<CoreVariable> lemuroidDefaults(
        const std::string& coreId,
        const std::optional<std::string>& preferredSystemId = std::nullopt);

/** A core option as the core tells it: "Name; first|second|third" (the first value is its default). */
struct VariableDescription {
    std::string name;
    std::vector<std::string> values;
};

/** Reads a core's option description; nothing if it isn't one. */
std::optional<VariableDescription> parseDescription(const std::string& description);

/** The value keys a setting shows, given the values the core offers. */
std::vector<std::string> entryValues(const ExposedSetting& setting, const std::vector<std::string>& coreValues);
/** As entryValues, with the setting's fields given one by one (platforms keep their own copy). */
std::vector<std::string> entryValues(
        const std::vector<std::string>& settingValues,
        const std::optional<std::vector<std::string>>& offeredValues,
        const std::vector<std::string>& appValues,
        const std::vector<std::string>& coreValues);

/**
 * The value a reset goes back to: the one NeoBandit sets ([lemuroidDefault]), else the core's own
 * default, else the first offered, else [current]; each only if offered.
 */
std::string defaultValue(
        const std::vector<std::string>& entryValues,
        const std::optional<std::string>& lemuroidDefault,
        const std::optional<std::string>& coreDefault,
        const std::string& current);

/** The position of [current] in [entryValues] (the first if it isn't there). */
int currentIndex(const std::vector<std::string>& entryValues, const std::string& current);

/** Whether a setting with these values is shown as a switch ("enabled"/"disabled" only). */
bool isSwitch(const std::vector<std::string>& entryValues);

/** A setting's values before any core has run: from the app's snapshot of the cores' options. */
struct SnapshotOption {
    std::string key;
    /** The value NeoBandit sets, if offered, else the core's default. */
    std::string current;
    std::string coreDefault;
    std::vector<std::string> values;
};

/**
 * [coreId]'s settings from the snapshot ({"CORE": {"key": {"values": [...], "default": "..."}}}), in
 * the order the consoles show them; settings missing from it are left out.
 */
std::vector<SnapshotOption> snapshotOptions(const std::string& coreId, const std::string& snapshotJson);

/** The firmware keeps up to 10 characters (UTF-16 units). */
inline constexpr int DS_USERNAME_MAX_LENGTH = 10;
/** The DS username as stored: trimmed, and cut to DS_USERNAME_MAX_LENGTH. */
std::string dsUsername(const std::string& value);

} // namespace lemuroid::coreoptions

#endif //LEMUROID_SHARED_COREOPTIONS_H
