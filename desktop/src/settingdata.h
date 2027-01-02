// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QString>
#include <QStringList>
#include <QVariant>

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "catalog/catalog.h"
#include "datafolder.h"
#include "library.h"
#include "settings.h"
#include "translate.h"

namespace app {

// What there is to choose, for the settings' window and for those of the full-screen UI.

/** Video filters: what's stored and its name. */
const std::vector<std::pair<QString, QString>>& videoFilters();
/** Their names, from 0 (low). */
const QStringList& hdQualities();
/** By PlaySettings::Fps. */
const QStringList& fpsModes();
/** What this system has: GraphicsApi and its name. */
std::vector<std::pair<QVariant, QString>> graphicsApis();
/** By Settings::startBigScreen. */
const QStringList& bigScreenStarts();
/** Internal resolutions for all systems: Settings::resolution() and its name. */
std::vector<std::pair<QVariant, QString>> resolutions();
/** 0: as many as the screen shows. */
const std::vector<int>& maxFpsChoices();
QString maxFpsName(int fps);
/** The pictures of the gamepads' buttons: Settings::buttonIcons() and its name. */
std::vector<std::pair<QString, QString>> buttonIcons();
/** Android's text for the settings that a game reads when it starts. */
inline constexpr const char* REOPEN = "core_settings_applies_after_reopening";

inline constexpr const char* NATIVE_NOTE = later("Cores that only have OpenGL use the card that the system chooses.");

inline constexpr const char* UNCAPPED_NOTE = later("Uncapped doesn't wait for the screen: less delay, but the picture can tear. Fast-forward goes over 60 too. Applies after reopening the game.");

/** A core's setting that can be changed. */
struct CoreSetting {
    lemuroid::catalog::ExposedSetting setting;
    std::vector<std::string> values;
    /** Without the user's choice. */
    std::string initial;
    /** The user's choice is kept under it. */
    QString key;

    QString name() const;
    QString nameOf(const std::string& value) const;
    bool isSwitch() const;
    std::string chosen(const Settings& settings) const;
    /** The default isn't kept. */
    void choose(Settings& settings, const std::string& value) const;
    /** What the core is told for [value]: the app's setting is what's chosen for all systems. */
    std::string inCore(const Settings& settings, const std::string& value) const;
};
std::vector<CoreSetting> coreSettings(const lemuroid::catalog::GameSystem& system);

/** A port of a console with more than one kind of controller. */
struct ControllerSetting {
    QString key, name;
    /** What's stored, and its name; the first one is the default, which isn't kept. */
    std::vector<std::pair<QString, QString>> kinds;

    QString chosen(const Settings& settings) const;
    void choose(Settings& settings, const QString& kind) const;
};
std::vector<ControllerSetting> controllerSettings(const lemuroid::catalog::GameSystem& system);
/** Of the core or of the controllers. */
bool hasCoreSettings(const lemuroid::catalog::GameSystem& system);
/** Its description is a warning: only powerful computers can. */
bool isDemanding(const lemuroid::catalog::ExposedSetting& setting);

struct BiosFile {
    QString name, system, description;
    enum class State { Found, Required, Recommended, Optional } state;
    QString stateName() const;
};
/** Those the cores need, see lemuroid::bios::listed(). */
std::vector<BiosFile> biosFiles(const DataFolder& data);

/** A BIOS file that isn't there and that games in the library need. */
struct NeededBios {
    QString file, system;
    /** Its games don't start without it. */
    bool required = false;
    int games = 0;
    /** The core only looks for it next to the games. */
    bool besideGames = false;

    /** "Sega CD · 3 games" */
    QString about() const;
};
/** Looks inside the .zip of arcade games, which may have theirs: from any thread. */
std::vector<NeededBios> neededBios(const std::vector<Game>& games, const DataFolder& data);
/** The headings of its lists, and where the files go. */
QString neededBiosTitle(bool required);
QString neededBiosPlace(const std::vector<NeededBios>& needed);

} // namespace app
