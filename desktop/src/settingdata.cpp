// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "settingdata.h"

#include <QFile>

#include <algorithm>
#include <set>

#include "bios/bios.h"
#include "coreoptions/coreoptions.h"
#include "screenslayout.h"
#include "texts.h"

namespace catalog = lemuroid::catalog;
namespace coreoptions = lemuroid::coreoptions;

namespace app {

const std::vector<std::pair<QString, QString>>& videoFilters() {
    static const std::vector<std::pair<QString, QString>> filters = {
        {"auto", tl("Auto")}, {"hd", tl("HD mode")}, {"crt", "CRT"}, {"lcd", "LCD"}, {"smooth", tl("Smooth")}, {"sharp", tl("Sharp")}, {"scale2x", tl("Scale2x")},
    };
    return filters;
}

const QStringList& hdQualities() {
    static const QStringList names = {tl("Low"), tl("Medium"), tl("High")};
    return names;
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

const QStringList& bigScreenStarts() {
    static const QStringList names = {tl("Desktop version"), tl("Full screen UI (when a gamepad is on)"), tl("Full screen UI")};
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

std::optional<FilterAdvice> filterAdvice(const Settings& settings, const std::string& coreId) {
    FilterAdvice advice;
    QStringList names;
    QString chosen;
    for (const auto* system : catalog::systemsForCore(coreId)) {
        const auto id = QString::fromStdString(system->dbName);
        const auto own = settings.systemFilter(id);
        const auto filter = own.isEmpty() ? settings.filter() : own;
        if (filter == "smooth" || filter == "sharp") continue;
        advice.systems.push_back(id);
        names << systemName(*system);
        // Not one of the automatic ones: the user wanted it.
        if (filter != "auto" && filter != "hd" && chosen.isEmpty()) {
            for (const auto& [each, name] : videoFilters()) if (each == filter) chosen = name;
        }
    }
    if (advice.systems.empty()) return std::nullopt;
    advice.message = text(chosen.isEmpty() ? "video_filter_resolution_message" : "video_filter_resolution_message_chosen");
    if (!chosen.isEmpty()) advice.message.replace("%1$s", chosen).replace("%2$s", names.join(", "));
    else advice.message.replace("%1$s", names.join(", "));
    return advice;
}

QString BiosFile::stateName() const {
    switch (state) {
        case State::Found: return tl("Found");
        case State::NotNeeded: return tl("Not needed");
        case State::Required: return tl("Required");
        case State::Recommended: return tl("Recommended");
        default: return tl("Optional");
    }
}

std::vector<BiosFile> biosFiles(const DataFolder& data) {
    const auto& all = lemuroid::bios::supportedBios();
    const auto detected = lemuroid::bios::detected(data.bios());
    std::set<std::string> groupsFound;
    for (size_t i = 0; i < all.size(); i++) if (detected[i]) groupsFound.insert(all[i].group);
    std::vector<BiosFile> files;
    for (size_t i = 0; i < all.size(); i++) {
        using lemuroid::bios::Need;
        using State = BiosFile::State;
        const auto* system = catalog::findSystemById(all[i].systemId);
        const auto state = detected[i] ? State::Found : !all[i].group.empty() && groupsFound.contains(all[i].group) ? State::NotNeeded :
                           all[i].need == Need::Required ? State::Required : all[i].need == Need::Recommended ? State::Recommended : State::Optional;
        files.push_back({QString::fromStdString(all[i].displayName()), system != nullptr ? systemName(*system) : QString(), QString::fromStdString(all[i].description), state});
    }
    return files;
}

} // namespace app
