// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit, based on Lemuroid by Filippo Scognamiglio (GameSystem.kt, CoreID.kt, ...).

#ifndef LEMUROID_SHARED_CATALOG_H
#define LEMUROID_SHARED_CATALOG_H

#include <map>
#include <optional>
#include <string>
#include <vector>

/**
 * The systems and cores the app supports, with each core's settings, controllers and BIOS files.
 *
 * Texts are string ids (Android resource names, e.g. "game_system_title_nes"); each platform shows
 * them in the user's language. Ids such as "NES" or "FCEUMM" match the apps' own constants.
 */
namespace lemuroid::catalog {

struct Core {
    std::string id;               // e.g. "FCEUMM"
    std::string coreName;         // libretro name, e.g. "fceumm"
    std::string displayName;      // RetroArch's, which its folders have too, e.g. "FCEUmm"
    std::string libretroFileName; // Android library, e.g. "libfceumm_libretro_android.so"
};

struct CoreVariable {
    std::string key;
    std::string value;
};

/** A core setting shown to the user. */
struct ExposedSetting {
    struct Value {
        std::string key;
        std::string title;
    };

    /**
     * May contain "{game}", replaced by the game's file name without extension, for options a core
     * names after the game (FBNeo's DIP switches): one setting then applies to every game.
     */
    std::string key;
    std::string title;
    std::vector<Value> values = {};
    /** Groups settings in the menus (a divider between sections). */
    int section = 0;
    /** Shown with the choices (e.g. a warning). */
    std::optional<std::string> description = std::nullopt;
    /** The values offered, instead of all the core's. The core must accept them. */
    std::optional<std::vector<std::string>> offeredValues = std::nullopt;
    /** Values the app turns into core values itself (the screens layout's "auto"). */
    std::vector<std::string> appValues = {};
    /**
     * The core's values for each step of the app's own internal resolution setting (see
     * coreoptions::RESOLUTIONS), which this one follows while its value is coreoptions::GENERAL.
     */
    std::vector<std::string> resolutions = {};
    /** The core reads it only when a game starts: a change shows after closing and opening it again. */
    bool needsRestart = false;
};

/** When a setting has a value, other core options are set too. */
struct LinkedSetting {
    CoreVariable when;
    std::vector<CoreVariable> set;
};

struct ControllerConfig {
    std::string name;
    std::string displayName;
    std::string touchControllerId;
    bool allowTouchRotation = false;
    bool allowTouchOverlay = true;
    /** In landscape, the most of the screen's width each side of the controls may take. */
    std::optional<float> landscapeSideMaxFraction = std::nullopt;
    bool mergeDPADAndLeftStickEvents = false;
    /** With mergeDPADAndLeftStickEvents, a gamepad's d-pad and left stick only move the d-pad. */
    bool mergeIntoDPADOnly = false;
    std::optional<std::string> libretroDescriptor = std::nullopt;
    std::optional<int> libretroId = std::nullopt;
    /** Tilt sensor choices (e.g. "TILT_CONFIGURATION_CROSS"). */
    std::vector<std::string> tiltConfigurations = {};
};

struct ControllerPort {
    int port;
    std::vector<ControllerConfig> configs;
};

struct RegionalBios {
    std::string region;
    std::string file;
};

struct SystemCoreConfig {
    std::string coreId;
    std::vector<ControllerPort> controllers;
    std::vector<ExposedSetting> exposedSettings = {};
    std::vector<ExposedSetting> exposedAdvancedSettings = {};
    std::vector<CoreVariable> defaultSettings = {};
    std::vector<LinkedSetting> linkedSettings = {};
    bool statesSupported = true;
    /** About 10 MB or more each, compressed: not sent to the cloud unless asked for. */
    bool heavyStates = false;
    bool rumbleSupported = false;
    std::vector<std::string> requiredBIOSFiles = {};
    std::vector<RegionalBios> regionalBIOSFiles = {};
    int statesVersion = 0;
    bool supportsLibretroVFS = false;
    bool skipDuplicateFrames = true;
    /** Only these processor architectures (Android ABIs, e.g. "arm64-v8a"); empty: all. */
    std::optional<std::vector<std::string>> supportedOnlyArchitectures = std::nullopt;
    bool supportsMicrophone = false;
};

struct ScanOptions {
    bool scanByFilename = true;
    bool scanByUniqueExtension = true;
    bool scanByPathAndFilename = false;
    bool scanByPathAndSupportedExtensions = true;
};

struct GameSystem {
    std::string id;       // e.g. "NES"
    std::string dbName;   // game database name, e.g. "nes"
    /** Folder name for the system's saves, states, covers and cheats (ES-DE's name, e.g. "genesis"). */
    std::string folder;
    /** Folder name created in the ROMs folder (ES-DE's, capitalized for reading, e.g. "Genesis"). */
    std::string romFolder;
    std::string libretroFullName;
    std::string title;
    std::string shortTitle;
    std::vector<SystemCoreConfig> cores;
    std::vector<std::string> uniqueExtensions;
    ScanOptions scanOptions = {};
    /** Empty: the unique extensions. */
    std::vector<std::string> supportedExtensions = {};
    bool hasMultiDiskSupport = false;
    bool fastForwardSupport = true;
    bool hasTouchScreen = false;

    const std::vector<std::string>& extensions() const {
        return supportedExtensions.empty() ? uniqueExtensions : supportedExtensions;
    }
};

/** Every core, in the apps' order. */
const std::vector<Core>& cores();

/** Every system, hidden ones included. */
const std::vector<GameSystem>& allSystems();

/** Systems kept in the code but hidden from the app until they work well enough. */
const std::vector<std::string>& hiddenSystems();

/** The systems shown in the app. */
std::vector<const GameSystem*> visibleSystems();

const GameSystem* findSystemById(const std::string& id);
const GameSystem* findSystemByDbName(const std::string& dbName);
const Core* findCore(const std::string& id);

/** The visible system whose unique extension this is (any case), or null. */
const GameSystem* findByUniqueExtension(const std::string& extension);

/** Every file extension a visible system can open. */
std::vector<std::string> supportedExtensions();

/** The visible systems a core runs. */
std::vector<const GameSystem*> systemsForCore(const std::string& coreId);

/** The cores of the visible systems. */
std::vector<const Core*> visibleCores();

/** The whole catalog as JSON (for apps that read it as data, e.g. Android through JNI). */
std::string toJson();

} // namespace lemuroid::catalog

#endif //LEMUROID_SHARED_CATALOG_H
