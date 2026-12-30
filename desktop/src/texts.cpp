// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "texts.h"

#include <algorithm>

#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QXmlStreamReader>

#include "translate.h"

namespace app {

namespace {

/** Android's way of writing them: \' \" \n and text in quotes. */
QString unescaped(QString text) {
    text = text.simplified();
    if (text.size() > 1 && text.startsWith('"') && text.endsWith('"')) text = text.mid(1, text.size() - 2);
    QString result;
    for (qsizetype i = 0; i < text.size(); i++) {
        if (text[i] == '\\' && i + 1 < text.size()) {
            i++;
            result += text[i] == 'n' ? QChar('\n') : text[i];
        } else {
            result += text[i];
        }
    }
    // For QString::arg().
    static const QRegularExpression NUMBERED("(%\\d)\\$[ds]");
    return result.replace(NUMBERED, "\\1");
}

/** [language]: a folder of them; empty: the English ones. */
QHash<QString, QString> load(const QString& language) {
    QHash<QString, QString> texts;
    for (const auto* name : {"systems.xml", "shared.xml", "app.xml"}) {
        QFile file(":/texts/" + language + (language.isEmpty() ? "" : "/") + name);
        if (!file.open(QIODevice::ReadOnly)) continue;
        QXmlStreamReader xml(&file);
        while (!xml.atEnd()) {
            if (xml.readNext() != QXmlStreamReader::StartElement || xml.name() != u"string") continue;
            const auto id = xml.attributes().value("name").toString();
            texts.insert(id, unescaped(xml.readElementText(QXmlStreamReader::IncludeChildElements)));
        }
    }
    return texts;
}

} // namespace

QHash<QString, QString> translatedTexts() {
    const auto english = load({}), translated = load(languageInUse());
    QHash<QString, QString> result;
    // The same one of two with the same English text, every time.
    auto ids = translated.keys();
    std::ranges::sort(ids);
    for (const auto& id : ids) if (const auto from = english.value(id); !from.isEmpty() && !result.contains(from)) result.insert(from, translated.value(id));
    return result;
}

QString text(const std::string& id) {
    static const auto texts = [] {
        auto all = load({});
        if (languageInUse() != "en") all.insert(load(languageInUse()));
        return all;
    }();
    return texts.value(QString::fromStdString(id));
}

QString systemName(const lemuroid::catalog::GameSystem& system) {
    const auto name = text(system.title);
    return name.isEmpty() ? QString::fromStdString(system.libretroFullName) : name;
}

QStringList systemsWithStates(bool heavy) {
    using Config = lemuroid::catalog::SystemCoreConfig;
    QStringList systems;
    for (const auto* system : lemuroid::catalog::visibleSystems()) {
        if (std::ranges::any_of(system->cores, &Config::statesSupported) && std::ranges::any_of(system->cores, &Config::heavyStates) == heavy) {
            systems << QString::fromStdString(system->dbName);
        }
    }
    return systems;
}

QString fullSystemName(const lemuroid::catalog::GameSystem& system) {
    // Those that aren't the same as systemName().
    static const QHash<QString, QString> names = {
        {"NES", "Nintendo Entertainment System (NES) / Famicom"}, {"SNES", "Super Nintendo Entertainment System (SNES) / Super Famicom"},
        {"PSP", "PlayStation Portable (PSP)"},
        {"SG1000", "Sega SG-1000"}, {"GENESIS", "Sega Genesis / Mega Drive"}, {"SEGACD", "Sega CD / Mega-CD"}, {"DREAMCAST", "Sega Dreamcast"}, {"GG", "Sega Game Gear"},
        {"FBNEO", later("Arcade and Neo Geo")}, {"MAME2003PLUS", later("Arcade")},
        {"PC_ENGINE", "PC Engine / TurboGrafx-16"}, {"INTELLIVISION", "Mattel Intellivision"}, {"DOS", later("DOS computers")},
    };
    auto name = names.value(QString::fromStdString(system.id));
    return name.isEmpty() ? systemName(system) : tl(name);
}

QString coreTitle(const lemuroid::catalog::GameSystem& system) {
    const auto& id = system.cores.front().coreId;
    // As in the credits; the catalog has shorter ones.
    static const QHash<QString, QString> names = {
        {"MUPEN64_PLUS_NEXT", "Mupen64Plus-Next"}, {"PCSX_REARMED", "PCSX-ReARMed"}, {"FBNEO", "FinalBurn Neo"}, {"MAME2003PLUS", "MAME 2003-Plus"},
        {"MEDNAFEN_PCE_FAST", "Beetle PCE Fast"}, {"MEDNAFEN_NGP", "Beetle NeoPop"}, {"DOSBOX_PURE", "DOSBox Pure"},
    };
    const auto name = names.value(QString::fromStdString(id));
    if (!name.isEmpty()) return name;
    const auto* core = lemuroid::catalog::findCore(id);
    return core != nullptr ? QString::fromStdString(core->displayName) : QString::fromStdString(id);
}

QString systemGroup(const lemuroid::catalog::GameSystem& system) {
    auto group = QString::fromStdString(system.title);
    group.remove("game_system_title_");
    if (group.startsWith("arcade")) return "arcade";
    if (group == "scd") return "genesis";
    if (group == "nds") return "ds";
    if (group == "ngc") return "ngp";
    if (group == "wsc") return "ws";
    return group;
}

QString groupName(const QString& group) {
    if (group == "arcade") return tl("Arcade");
    for (const auto* system : lemuroid::catalog::visibleSystems()) {
        if (systemGroup(*system) == group) return systemName(*system);
    }
    return group;
}

const std::vector<Maker>& systemsByMaker() {
    static const auto all = [] {
        const std::vector<std::pair<const char*, std::vector<const char*>>> order = {
            {"Nintendo", {"NES", "SNES", "N64", "VIRTUALBOY", "GB", "GBC", "GBA", "NDS", "NINTENDO_3DS", "POKEMINI"}},
            {"Sony", {"PSX", "PSP"}},
            {"Sega", {"SG1000", "SMS", "GENESIS", "SEGACD", "SEGA32X", "DREAMCAST", "GG"}},
            {later("Arcade"), {"FBNEO", "MAME2003PLUS"}},
            {"SNK", {"NEOGEOCD", "NGP", "NGC"}},
            {"Atari", {"ATARI2600", "ATARI5200", "ATARI7800", "LYNX"}},
            {later("Others"), {"PC_ENGINE", "WS", "WSC", "COLECOVISION", "INTELLIVISION", "VECTREX", "DOS"}},
        };
        auto left = lemuroid::catalog::visibleSystems();
        std::vector<Maker> makers;
        for (const auto& [name, ids] : order) {
            Maker maker {name, {}};
            for (const char* id : ids) {
                const auto found = std::ranges::find_if(left, [&](const auto* system) { return system->id == id; });
                if (found == left.end()) continue;
                maker.systems.push_back(*found);
                left.erase(found);
            }
            makers.push_back(std::move(maker));
        }
        // New ones, until they get a place above.
        makers.back().systems.insert(makers.back().systems.end(), left.begin(), left.end());
        return makers;
    }();
    return all;
}

} // namespace app
