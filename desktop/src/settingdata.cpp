// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "settingdata.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <map>

#include "bios/bios.h"
#include "controllertypes.h"
#include "coreoptions/coreoptions.h"
#include "input/controllers.h"
#include "library/arcade.h"
#include "screenslayout.h"
#include "texts.h"
#include "util/files.h"

namespace catalog = lemuroid::catalog;
namespace coreoptions = lemuroid::coreoptions;

namespace app {

const std::vector<std::pair<QString, QString>>& videoFilters() {
    static const std::vector<std::pair<QString, QString>> filters = {
        {"auto", text("shader_filter_names_auto")}, {"hd", text("shader_filter_names_hd")},
        {"sharp", text("shader_filter_names_sharp")}, {"scale2x", text("shader_filter_names_scale2x")}, {"smooth", text("shader_filter_names_smooth")},
        {"crt", text("shader_filter_names_crt")}, {"lcd", text("shader_filter_names_lcd")},
    };
    return filters;
}

const QStringList& hdQualities() {
    static const QStringList names = {tl("Low"), tl("Medium"), tl("High")};
    return names;
}

std::vector<std::pair<QVariant, QString>> resolutions() {
    std::vector<std::pair<QVariant, QString>> all;
    for (const QString value : coreoptions::RESOLUTIONS) all.emplace_back(value, all.empty() ? text("value_resolution_native") : value);
    return all;
}

const std::vector<int>& maxFpsChoices() {
    // The usual screens' rates.
    static const std::vector<int> all = {0, 30, 60, 75, 90, 120, 144, 165, 240, PlaySettings::UNCAPPED};
    return all;
}

QString maxFpsName(int fps) { return fps == 0 ? tl("Same as screen") : fps == PlaySettings::UNCAPPED ? tl("Uncapped") : QString::number(fps); }

std::vector<std::pair<QString, QString>> buttonIcons() {
    return {{QString(), tl("Automatic")}, {"xbox", "Xbox"}, {"playstation", "PlayStation"}, {"switch", "Nintendo"}, {"generic", tl("By position")}};
}

const QStringList& fpsModes() {
    static const QStringList names = {tl("Off"), tl("FPS and speed"), tl("Detailed")};
    return names;
}

std::vector<std::pair<QVariant, QString>> graphicsApis() {
    using enum GraphicsApi;
    std::vector<std::pair<QVariant, QString>> all;
    for (const auto api : {Automatic, Vulkan, OpenGL, Direct3D12, Direct3D11}) {
        if (hasGraphicsApi(api)) all.emplace_back(int(api), api == Automatic ? tl("Automatic") : QString(nameOf(api)));
    }
    return all;
}

const QStringList& bigScreenStarts() {
    static const QStringList names = {tl("Desktop UI"), tl("Full screen UI (when a gamepad is on)"), tl("Full screen UI")};
    return names;
}

static const std::string& snapshot() {
    static const std::string json = [] {
        QFile file(":/data/core_options_snapshot.json");
        return file.open(QIODevice::ReadOnly) ? file.readAll().toStdString() : std::string();
    }();
    return json;
}

std::vector<CoreSetting> coreSettings(const catalog::GameSystem& system) {
    std::vector<CoreSetting> result;
    const auto& config = system.cores.front();
    const auto* core = catalog::findCore(config.coreId);
    if (core == nullptr) return result;
    const auto known = coreoptions::snapshotOptions(core->id, snapshot());
    const auto defaults = coreoptions::lemuroidDefaults(core->id, system.id);
    std::vector<catalog::ExposedSetting> all = config.exposedSettings;
    all.insert(all.end(), config.exposedAdvancedSettings.begin(), config.exposedAdvancedSettings.end());
    for (const auto& setting : all) {
        std::vector<std::string> coreValues;
        std::optional<std::string> coreDefault, ownDefault;
        for (const auto& option : known) {
            if (option.key != setting.key) continue;
            coreValues = option.values;
            coreDefault = option.coreDefault;
        }
        for (const auto& value : defaults) if (value.key == setting.key) ownDefault = value.value;
        // Not known without running the core: its own values.
        if (coreValues.empty()) for (const auto& value : setting.values) coreValues.push_back(value.key);
        auto values = coreoptions::entryValues(setting, coreValues);
        std::erase(values, std::string(coreoptions::SCREENS_LAYOUT_AUTO));
        if (ownDefault == coreoptions::SCREENS_LAYOUT_AUTO) ownDefault = sideBySide(setting.key);
        if (values.empty()) continue;
        auto initial = coreoptions::defaultValue(values, ownDefault, coreDefault, values.front());
        result.push_back({setting, std::move(values), std::move(initial), QString::fromStdString(coreoptions::preferenceKey(setting.key, core->coreName))});
    }
    return result;
}

std::vector<ControllerSetting> controllerSettings(const catalog::GameSystem& system) {
    std::vector<ControllerSetting> result;
    for (const auto& port : system.cores.front().controllers) {
        if (port.configs.size() < 2) continue;
        ControllerSetting setting {QString::fromStdString(ControllerTypes::keyOf(system, port.port)), text("core_settings_controller").arg(QString::number(port.port + 1)), {}};
        if (lemuroid::input::supportsAutomatic(port.configs)) setting.kinds.emplace_back(lemuroid::input::AUTOMATIC, text("controller_automatic"));
        for (const auto& kind : port.configs) setting.kinds.emplace_back(QString::fromStdString(kind.name), text(kind.displayName));
        result.push_back(std::move(setting));
    }
    return result;
}

QString ControllerSetting::chosen(const Settings& settings) const {
    const auto own = settings.coreChoice(key);
    return own.isEmpty() ? kinds.front().first : own;
}

void ControllerSetting::choose(Settings& settings, const QString& kind) const {
    if (kind == kinds.front().first) settings.clearCoreChoice(key);
    else settings.setCoreChoice(key, kind);
}

bool hasCoreSettings(const catalog::GameSystem& system) { return !coreSettings(system).empty() || !controllerSettings(system).empty(); }

bool isDemanding(const catalog::ExposedSetting& setting) { return setting.description == "setting_description_internal_resolution"; }

QString CoreSetting::name() const {
    const auto name = text(setting.title);
    return name.isEmpty() ? QString::fromStdString(setting.key) : name;
}

QString CoreSetting::nameOf(const std::string& value) const {
    for (const auto& named : setting.values) if (named.key == value) if (const auto title = text(named.title); !title.isEmpty()) return title;
    auto title = QString::fromStdString(value);
    title.replace('_', ' ');
    if (!title.isEmpty()) title[0] = title[0].toUpper();
    return title;
}

bool CoreSetting::isSwitch() const { return coreoptions::isSwitch(values); }

std::string CoreSetting::chosen(const Settings& settings) const {
    const auto own = settings.coreChoice(key).toStdString();
    return own.empty() ? initial : own;
}

void CoreSetting::choose(Settings& settings, const std::string& value) const {
    if (value == initial) settings.clearCoreChoice(key);
    else settings.setCoreChoice(key, QString::fromStdString(value));
}

std::string CoreSetting::inCore(const Settings& settings, const std::string& value) const {
    return coreoptions::coreValue(setting, value, settings.resolution().toStdString());
}

QString BiosFile::stateName() const {
    switch (state) {
        case State::Found: return tl("Found");
        case State::Required: return tl("Required");
        case State::Recommended: return tl("Recommended");
        default: return tl("Optional");
    }
}

std::vector<BiosFile> biosFiles(const DataFolder& data) {
    std::vector<BiosFile> files;
    for (const auto& [index, found] : lemuroid::bios::listed(data.bios())) {
        using lemuroid::bios::Need;
        using State = BiosFile::State;
        const auto& bios = lemuroid::bios::supportedBios()[index];
        const auto* system = catalog::findSystemById(bios.systemId);
        const auto state = found ? State::Found : bios.need == Need::Required ? State::Required : bios.need == Need::Recommended ? State::Recommended : State::Optional;
        files.push_back({QString::fromStdString(bios.displayName()), system != nullptr ? systemName(*system) : QString(), QString::fromStdString(bios.description), state});
    }
    return files;
}

QString NeededBios::about() const { return system + " · " + (games == 1 ? tl("1 game") : tl("%1 games").arg(games)); }

std::vector<NeededBios> neededBios(const std::vector<Game>& games, const DataFolder& data) {
    namespace arcade = lemuroid::arcade;
    std::vector<lemuroid::bios::CheckedGame> checked;
    // In the BIOS folder or next to games, the same file is for many of them.
    std::map<std::string, bool> known;
    const auto has = [&](const std::string& zip, const arcade::BiosSet& bios) {
        const auto [place, isNew] = known.emplace(zip, false);
        if (isNew) place->second = arcade::has(zip, bios);
        return place->second;
    };
    std::map<const arcade::BiosSet*, bool> inFolder;
    for (const auto& game : games) {
        lemuroid::bios::CheckedGame one {game.system->dbName, game.system->cores.front().coreId, game.title.toStdString()};
        const auto romset = arcade::find(one.system, game.fileName.toStdString());
        if (romset && romset->bios != nullptr) {
            const auto& bios = *romset->bios;
            const auto [place, isNew] = inFolder.emplace(&bios, false);
            if (isNew) place->second = arcade::inSystemFolder(one.system, data.bios(), bios);
            const auto folder = QFileInfo(game.path).path().toStdString();
            const auto isThere = [&](const std::string& zip) { return has(lemuroid::files::join(folder, zip), bios); };
            if (!place->second && !std::ranges::any_of(romset->zips, isThere)) one.missingArcadeBios = bios.name + ".zip";
        }
        checked.push_back(std::move(one));
    }
    std::vector<NeededBios> result;
    for (const auto& [system, file, need, count] : lemuroid::bios::neededFiles(checked, data.bios())) {
        result.push_back({QString::fromStdString(file), systemName(*catalog::findSystemByDbName(system)), need == lemuroid::bios::Need::Required, count, system == "mame2003plus"});
    }
    return result;
}

QString neededBiosTitle(bool required) { return text(required ? "settings_bios_required" : "settings_bios_recommended"); }

QString neededBiosPlace(const std::vector<NeededBios>& needed) {
    QStringList places;
    const auto isBeside = [](const NeededBios& one) { return one.besideGames; };
    if (!std::ranges::all_of(needed, isBeside)) places << text("bios_check_place");
    if (std::ranges::any_of(needed, isBeside)) places << text("bios_check_mame");
    return places.join(' ');
}

} // namespace app
