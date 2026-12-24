// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QLocale>
#include <QPointer>
#include <QThreadPool>
#include <QUrl>

#include <algorithm>

#include "artwork.h"
#include "bigpages.h"
#include "controlspage.h"
#include "coreoptions/coreoptions.h"
#include "coversimport.h"
#include "mainwindow.h"
#include "microphone.h"
#include "saves/saves.h"
#include "texts.h"
#include "theme.h"
#include "vulkanwindow.h"

// The settings of the full-screen UI: the same as those of the settings' window, but for what is only the desktop version's.

namespace catalog = lemuroid::catalog;
using bigscreen::Ui;

namespace app {

namespace {

const QString NATIVE_NOTE = "They need a game restart. Cores that can't use Vulkan still use OpenGL, on the card that the system chooses.";

QString native(const std::string& path) { return QDir::toNativeSeparators(QString::fromStdString(path)); }

/** A key's or button's name, with words for PlayStation's signs: the font has none. */
QString written(bool keyboard, int code) {
    auto name = codeName(keyboard, code);
    for (const auto& [sign, word] : {std::pair(u'\u2715', "Cross"), {u'\u25CB', "Circle"}, {u'\u25A1', "Square"}, {u'\u25B3', "Triangle"}}) name.replace(QChar(sign), QString(word));
    return name;
}

} // namespace

BigScreen::Page BigScreen::categoryPage(int chosen, Surface on) {
    switch (chosen) {
        case 0: return generalPage(on);
        case 1: return libraryPage(on);
        case 2: return videoPage(on);
        case 3: return gamesPage(on);
        case 4: return controlsPage(on);
        case 5: return drivePage(on);
        default: return aboutPage(on);
    }
}

BigScreen::Page BigScreen::allSettingsPage(Surface on) {
    Page page {.title = "Settings"};
    // The controls are in the menu itself.
    const std::pair<int, const char*> all[] = {{0, "settings"}, {1, "games"}, {2, "filter"}, {3, "play"}, {5, "save"}};
    for (const auto& [number, icon] : all) {
        page.rows.push_back(link(QString::fromStdString(categoryPage(number, on).title), [this, number, on] { open(on, [this, number, on] { return categoryPage(number, on); }); }, icon));
    }
    if (window.playingSystem != nullptr && !coreSettings(*window.playingSystem).empty()) {
        page.rows.insert(page.rows.begin(), link("Core settings", [this, on, system = window.playingSystem] { open(on, [this, on, system] { return corePage(*system, on); }); }, "games", systemName(*window.playingSystem)));
    }
    return page;
}

BigScreen::Page BigScreen::generalPage(Surface on) {
    auto& settings = window.settings;
    Page page {.title = "General"};
    page.rows.push_back(heading("Look"));
    page.rows.push_back(choice(on, "Theme", {{"system", "Follow system"}, {"light", "Light"}, {"dark", "Dark"}, {"black", "OLED Black"}}, settings.theme(), [this](const QVariant& theme) {
        window.settings.setTheme(theme.toString());
        window.updateTheme();
    }));
    Choices names;
    std::vector<QColor> samples;
    if (systemHasAccent()) {
        names.emplace_back("system", "Follow system");
        samples.emplace_back();
    }
    for (const auto& [id, name, sample] : accentColors()) {
        names.emplace_back(id, name);
        samples.push_back(sample);
    }
    auto color = choice(on, "App color", names, accentInUse(settings.accentColor()), [this](const QVariant& id) {
        window.settings.setAccentColor(id.toString());
        window.updateTheme();
    });
    for (size_t i = 0; i < samples.size(); i++) if (samples[i].isValid()) color.choices[i].color = bigscreen::solid(samples[i].rgb() & 0xffffff);
    page.rows.push_back(std::move(color));
    auto tint = toggle(on, "Tint the background with the app color", settings.backgroundTint(), [this](bool now) {
        window.settings.setBackgroundTint(now);
        window.updateTheme();
    });
    tint.disabled = settings.theme() == "black";
    page.rows.push_back(std::move(tint));

    page.rows.push_back(heading("Start"));
    page.rows.push_back(choice(on, "Start in the full screen UI", {{0, bigScreenStarts()[0]}, {1, bigScreenStarts()[1]}, {2, bigScreenStarts()[2]}}, settings.startBigScreen(),
                               [this](const QVariant& when) { window.settings.setStartBigScreen(when.toInt()); }));
    page.rows.push_back(toggle(on, "Open the last game when the app starts", settings.openLastGame(), [this](bool now) { window.settings.setOpenLastGame(now); }));

    page.rows.push_back(heading("Screenshots"));
    const auto setScreenshots = [this, on](const QString& folder) {
        window.settings.setScreenshots(folder);
        window.updatePlay();
        show(on);
    };
    auto folder = link("Folder", [this, on, setScreenshots] { browse(on, "Folder for screenshots", {}, setScreenshots); });
    folder.detail = QDir::toNativeSeparators(settings.screenshots()).toStdString();
    page.rows.push_back(std::move(folder));
    page.rows.push_back(action("Use the default folder", [setScreenshots] { setScreenshots({}); }));

    page.rows.push_back(heading("Updates"));
    page.rows.push_back(choice(on, "Check for updates", {{0, "Never"}, {1, "Daily"}, {7, "Weekly"}, {30, "Monthly"}}, settings.updateDays(), [this](const QVariant& days) { window.settings.setUpdateDays(days.toInt()); }));
    page.rows.push_back(action("Check now", [this] { window.checkForUpdates(true); }));

    page.rows.push_back(heading(""));
    auto reset = action("Reset all settings", [this] {
        ask("Reset all settings", "Set every setting back to its default, the controls and the systems' included?\n\nYour games folders, favorites, play time, saves and covers are kept.", "Reset", [this] {
            window.resetSettings();
            refresh();
        });
    });
    reset.danger = true;
    page.rows.push_back(std::move(reset));
    return page;
}

BigScreen::Page BigScreen::libraryPage(Surface on) {
    auto& settings = window.settings;
    Page page {.title = "Library"};
    page.rows.push_back(heading("Games folders"));
    for (const auto& folder : settings.gameFolders()) {
        auto row = action(QDir::toNativeSeparators(folder), [this, on, folder] {
            ask("Remove this folder?", QDir::toNativeSeparators(folder) + "\n\nNo file is deleted, and favorites and play time are kept.", "Remove", [this, on, folder] {
                auto all = window.settings.gameFolders();
                all.removeAll(folder);
                window.settings.setGameFolders(all);
                window.rescan();
                show(on);
            });
        }, "open", "Remove");
        page.rows.push_back(std::move(row));
    }
    page.rows.push_back(link("Add a folder", [this, on] {
        browse(on, "Choose your games folder", {}, [this, on](const QString& folder) {
            window.addFolder(folder);
            show(on);
        });
    }));
    page.rows.push_back(action("Look for new games", [this] {
        window.rescan();
        toast("Looking for games...");
    }));
    page.rows.push_back(action("Rebuild the library", [this] { window.rebuildLibrary(); }));
    page.rows.push_back(note("Games in " + native(window.data.roms()) + ", and in folders inside these, are found too. Those in a folder named after their system (\"PSX\", \"Dreamcast\", \"FBNeo\"...) are always recognized."));

    page.rows.push_back(heading("Artwork"));
    Choices kinds;
    for (const auto& kind : artworks()) kinds.emplace_back(kind.id, kind.name);
    page.rows.push_back(choice(on, "Type", kinds, settings.artwork(), [this](const QVariant& id) {
        window.settings.setArtwork(id.toString());
        window.updateCovers();
    }));
    page.rows.push_back(toggle(on, "Download it as games are shown", settings.downloadCovers(), [this](bool now) {
        window.settings.setDownloadCovers(now);
        window.updateCovers();
    }));
    page.rows.push_back(action("Download all artwork", [this] {
        window.covers.downloadAll(window.library.games());
        toast("Downloading artwork...");
    }));
    page.rows.push_back(action("Download all cheats", [this] {
        window.cheatDownloads.start(window.library.games());
        toast("Downloading cheats...");
    }));
    page.rows.push_back(link("Filter and artwork of each system", [this, on] {
        open(on, [this, on] { return systemsPage("Filter and artwork", on, [this](const auto& system, Surface where) { return systemLookPage(system, where); }); });
    }));

    page.rows.push_back(heading("From other emulators"));
    page.rows.push_back(link("Import saves", [this, on] { browse(on, "The other emulator's folder, or a ZIP file", {"zip"}, [this](const QString& source) { window.importSaves(source); }); }));
    page.rows.push_back(link("Import RetroArch artwork", [this, on] { browse(on, "RetroArch's folder, or its thumbnails folder", {}, [this](const QString& folder) { window.importCoversFrom(folder); }); }));

    page.rows.push_back(heading("BIOS"));
    page.rows.push_back(link("BIOS files", [this, on] { open(on, [this] { return biosPage(); }); }));
    return page;
}

BigScreen::Page BigScreen::videoPage(Surface on) {
    auto& settings = window.settings;
    const auto change = [this](auto set) {
        return [this, set](const QVariant& value) {
            set(window.settings, value);
            window.updatePlay();
        };
    };
    Page page {.title = "Video and sound"};
    page.rows.push_back(heading("Picture"));
    Choices filters, qualities, modes, limits;
    for (const auto& [id, name] : videoFilters()) filters.emplace_back(id, name);
    for (int i = 0; i < int(hdQualities().size()); i++) qualities.emplace_back(i, hdQualities()[i]);
    page.rows.push_back(choice(on, "Video filter", filters, settings.filter(), change([](Settings& to, const QVariant& id) { to.setFilter(id.toString()); })));
    page.rows.push_back(choice(on, "HD mode quality", qualities, settings.hdQuality(), change([](Settings& to, const QVariant& quality) { to.setHdQuality(quality.toInt()); })));
    page.rows.push_back(note(text("video_filter_warning"), true));
    auto immersive = toggle(on, text("settings_title_immersive_mode"), settings.immersive(), [this](bool now) {
        window.settings.setImmersive(now);
        window.updatePlay();
    });
    immersive.detail = text("settings_description_immersive_mode").toStdString();
    page.rows.push_back(std::move(immersive));
    page.rows.push_back(link("Filter and artwork of each system", [this, on] {
        open(on, [this, on] { return systemsPage("Filter and artwork", on, [this](const auto& system, Surface where) { return systemLookPage(system, where); }); });
    }));

    page.rows.push_back(heading("Graphics"));
    page.rows.push_back(choice(on, "Graphics API", {{false, "OpenGL"}, {true, "Vulkan"}}, settings.vulkan(), change([](Settings& to, const QVariant& vulkan) { to.setVulkan(vulkan.toBool()); })));
    if (!cardsKnown) {
        // Asking the drivers may take a moment.
        cardsKnown = true;
        pool.start([this] {
            QStringList names;
            for (const auto& name : graphicsCards()) names << QString::fromStdString(name);
            QMetaObject::invokeMethod(this, [this, names] {
                cards = names;
                refresh();
            });
        });
    }
    Choices choices {{QString(), "Automatic"}};
    for (const auto& name : cards) choices.emplace_back(name, name);
    if (const auto chosen = settings.graphicsCard(); !chosen.isEmpty() && !cards.contains(chosen)) choices.emplace_back(chosen, chosen);
    auto card = choice(on, "Graphics card", choices, settings.graphicsCard(), change([](Settings& to, const QVariant& name) { to.setGraphicsCard(name.toString()); }));
    card.disabled = !settings.vulkan();
    page.rows.push_back(std::move(card));
    page.rows.push_back(note(NATIVE_NOTE));

    page.rows.push_back(heading("Frame rate"));
    for (const int fps : maxFpsChoices()) limits.emplace_back(fps, maxFpsName(fps));
    for (int i = 0; i < int(fpsModes().size()); i++) modes.emplace_back(i, fpsModes()[i]);
    page.rows.push_back(choice(on, "Max FPS", limits, settings.maxFps(), change([](Settings& to, const QVariant& fps) { to.setMaxFps(fps.toInt()); })));
    page.rows.push_back(choice(on, "Show FPS", modes, settings.fpsMode(), change([](Settings& to, const QVariant& mode) { to.setFpsMode(mode.toInt()); })));
    page.rows.push_back(choice(on, "Place of the FPS", {{false, "Top left"}, {true, "Top right"}}, settings.fpsOnRight(), change([](Settings& to, const QVariant& right) { to.setFpsOnRight(right.toBool()); })));

    page.rows.push_back(heading("Sound"));
    page.rows.push_back(slider("Volume", settings.volume(), [this](int volume) {
        window.settings.setVolume(volume);
        window.updatePlay();
    }));
    Choices inputs {{QString::fromStdString(DEFAULT_MICROPHONE), "Follow system"}, {QString::fromStdString(NO_MICROPHONE), "Off"}};
    for (const auto& name : microphones()) inputs.emplace_back(QString::fromStdString(name), QString::fromStdString(name));
    const auto chosen = settings.microphone();
    if (std::ranges::none_of(inputs, [&](const auto& input) { return input.first == chosen; })) inputs.emplace_back(chosen, chosen + " (not connected)");
    auto microphone = choice(on, "Microphone", inputs, chosen, change([](Settings& to, const QVariant& name) { to.setMicrophone(name.toString()); }));
    microphone.detail = "For Nintendo DS games. They only hear it while you hold L2.";
    page.rows.push_back(std::move(microphone));
    return page;
}

BigScreen::Page BigScreen::gamesPage(Surface on) {
    auto& settings = window.settings;
    const auto change = [this](auto set) {
        return [this, set](const auto& value) {
            set(window.settings, value);
            window.updatePlay();
        };
    };
    Page page {.title = "Games"};
    page.rows.push_back(heading("Autosave"));
    auto save = toggle(on, "Autosave on exit", settings.autoSave(), change([](Settings& to, bool now) { to.setAutoSave(now); }));
    save.detail = "Games continue from where you left them. What you save inside the game is always kept.";
    page.rows.push_back(std::move(save));
    Choices minutes {{0, "Off"}};
    for (int i = 5; i <= 30; i += 5) minutes.emplace_back(i, QString("Every %1 minutes").arg(i));
    page.rows.push_back(choice(on, "While playing", minutes, settings.autoSaveMinutes(), change([](Settings& to, const QVariant& value) { to.setAutoSaveMinutes(value.toInt()); })));
    page.rows.push_back(heading("Fast-forward"));
    page.rows.push_back(choice(on, "Speed", {{2, "x2"}, {4, "x4"}, {6, "x6"}, {8, "x8"}}, settings.fastForwardSpeed(), change([](Settings& to, const QVariant& speed) { to.setFastForwardSpeed(speed.toInt()); })));
    page.rows.push_back(choice(on, "Sound", {{"normal", "Normal"}, {"lower", "Lower volume"}, {"mute", "Mute"}}, settings.fastForwardSound(),
                               change([](Settings& to, const QVariant& sound) { to.setFastForwardSound(sound.toString()); })));
    auto lower = slider("Lower volume", settings.fastForwardVolume(), change([](Settings& to, int volume) { to.setFastForwardVolume(volume); }));
    lower.disabled = settings.fastForwardSound() != "lower";
    page.rows.push_back(std::move(lower));
    page.rows.push_back(heading("Other"));
    page.rows.push_back(toggle(on, "Pause on focus loss", settings.pauseInBackground(), change([](Settings& to, bool now) { to.setPauseInBackground(now); })));
    page.rows.push_back(link("Core settings", [this, on] {
        open(on, [this, on] { return systemsPage("Core settings", on, [this](const auto& system, Surface where) { return corePage(system, where); }); });
    }));
    return page;
}

// By system

BigScreen::Page BigScreen::systemsPage(const QString& title, Surface on, const std::function<Page(const catalog::GameSystem&, Surface)>& make) {
    Page page {.title = title.toStdString()};
    for (const auto& maker : systemsByMaker()) {
        page.rows.push_back(heading(maker.name));
        for (const auto* system : maker.systems) {
            if (system == window.playingSystem) page.start = int(page.rows.size());
            page.rows.push_back(link(systemName(*system), [this, on, system, make] { open(on, [on, system, make] { return make(*system, on); }); }));
        }
    }
    return page;
}

BigScreen::Page BigScreen::systemLookPage(const catalog::GameSystem& system, Surface on) {
    const auto id = QString::fromStdString(system.dbName);
    Page page {.title = systemName(system).toStdString(), .subtitle = "Filter and artwork"};
    Choices filters {{QString(), "Default"}}, kinds {{QString(), "Default"}};
    for (const auto& [filter, name] : videoFilters()) filters.emplace_back(filter, name);
    for (const auto& kind : artworks()) kinds.emplace_back(kind.id, kind.name);
    page.rows.push_back(choice(on, "Video filter", filters, window.settings.systemFilter(id), [this, id](const QVariant& filter) {
        window.settings.setSystemFilter(id, filter.toString());
        window.updatePlay();
    }));
    page.rows.push_back(choice(on, "Artwork", kinds, window.settings.systemArtwork(id), [this, id](const QVariant& kind) {
        window.settings.setSystemArtwork(id, kind.toString());
        window.updateCovers();
    }));
    page.rows.push_back(note("Default is the filter in Video and sound, and the artwork in Library."));
    page.rows.push_back(note(text("video_filter_warning"), true));
    return page;
}

void BigScreen::changeCore(const catalog::GameSystem& system, const CoreSetting& setting, const std::string& value) {
    const auto& core = system.cores.front().coreId;
    setting.choose(window.settings, value);
    window.player->setOption(core, {setting.setting.key, value});
}

void BigScreen::resetCore(const catalog::GameSystem& system) {
    if (system.cores.front().coreId == "MELONDS") window.settings.setDsUsername({});
    for (const auto& each : coreSettings(system)) if (!window.settings.coreChoice(each.key).isEmpty()) changeCore(system, each, each.initial);
}

BigScreen::Page BigScreen::corePage(const catalog::GameSystem& system, Surface on) {
    const auto& core = system.cores.front().coreId;
    Page page {.title = systemName(system).toStdString(), .subtitle = "Core settings"};
    const auto all = coreSettings(system);
    if (all.empty()) page.rows.push_back(note("It has none."));
    bool anyRestart = false;
    int section = all.empty() ? 0 : all.front().setting.section;
    const auto cache = lemuroid::saves::shaderCache(core);
    const auto folder = QString::fromStdString(window.data.shaderCache(core));
    const bool busy = window.playingSystem != nullptr && window.playingSystem->cores.front().coreId == core;
    for (const auto& each : all) {
        if (std::exchange(section, each.setting.section) != each.setting.section) page.rows.push_back(heading(""));
        anyRestart |= each.setting.needsRestart;
        const auto name = each.name() + (each.setting.needsRestart ? " *" : "");
        const auto now = each.chosen(window.settings);
        const bool isCache = cache && cache->option == each.setting.key;
        if (each.isSwitch()) {
            page.rows.push_back(toggle(on, name, now == "enabled", [this, &system, each, isCache, folder, busy](bool chosen) {
                changeCore(system, each, chosen ? "enabled" : "disabled");
                // A game has it open: then it goes when the next one starts.
                if (isCache && !chosen && !busy) QDir(folder).removeRecursively();
            }));
        } else {
            Choices choices;
            for (const auto& value : each.values) choices.emplace_back(QString::fromStdString(value), each.nameOf(value));
            const auto current = each.values[size_t(lemuroid::coreoptions::currentIndex(each.values, now))];
            page.rows.push_back(choice(on, name, choices, QString::fromStdString(current), [this, &system, each, current](const QVariant& chosen) {
                const auto value = chosen.toString().toStdString();
                changeCore(system, each, value);
                if (each.setting.raisesResolution && value != each.values.front() && value != current) askForFilter(system.cores.front().coreId);
            }));
        }
        if (each.setting.description) if (const auto more = text(*each.setting.description); !more.isEmpty()) page.rows.push_back(note(more, true));
        if (!isCache) continue;
        qint64 size = 0;
        QDirIterator files(folder, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (files.hasNext()) size += files.nextFileInfo().size();
        auto clear = action("Delete the shader cache", [this, on, folder] {
            if (!QDir(folder).removeRecursively()) tell("The shader cache couldn't be deleted:\n" + QDir::toNativeSeparators(folder));
            show(on);
        }, {}, size > 0 ? QLocale().formattedDataSize(size, 1, QLocale::DataSizeTraditionalFormat) : QString("Empty"));
        clear.disabled = size == 0 || busy;
        page.rows.push_back(std::move(clear));
        if (busy) page.rows.push_back(note("Close the game to delete it."));
    }
    if (core == "MELONDS") {
        page.rows.push_back(heading(""));
        const auto name = window.settings.dsUsername();
        auto row = action(text("core_settings_ds_username"), [this, on, name] {
            window.player->withBigScreen([this, on, name](Ui& ui) {
                ui.askText(text("core_settings_ds_username").toStdString(), name.toStdString(), 10, [this, on](const std::string& typed) {
                    window.settings.setDsUsername(QString::fromStdString(lemuroid::coreoptions::dsUsername(typed)));
                    show(on);
                });
            });
        }, {}, name.isEmpty() ? text("core_settings_ds_username_none") : name);
        row.detail = text("core_settings_ds_username_description").toStdString();
        page.rows.push_back(std::move(row));
    }
    if (anyRestart) page.rows.push_back(note("* Needs a game restart", true));
    if (!all.empty()) {
        page.rows.push_back(heading(""));
        page.rows.push_back(action("Reset this system", [this, on, &system] {
            ask("Reset this system", "Set the core settings of " + systemName(system) + " back to their defaults?", "Reset", [this, on, &system] {
                resetCore(system);
                show(on);
            });
        }));
    }
    return page;
}

void BigScreen::askForFilter(const std::string& coreId) {
    const auto advice = filterAdvice(window.settings, coreId);
    if (!advice) return;
    open(Surface::Popup, [this, advice] {
        Page page {.title = "Video filter", .subtitle = advice->message.toStdString()};
        for (const auto& [id, name] : {std::pair<QString, QString> {"smooth", "Smooth"}, {"sharp", "Sharp"}}) {
            page.rows.push_back(action(name, [this, advice, id = id] {
                for (const auto& system : advice->systems) window.settings.setSystemFilter(system, id);
                window.updatePlay();
                goBack(Surface::Popup);
            }));
        }
        page.rows.push_back(action("Keep it", [this] { goBack(Surface::Popup); }));
        return page;
    });
}

BigScreen::Page BigScreen::biosPage() {
    Page page {.title = "BIOS files"};
    page.rows.push_back(note("Put them in " + native(window.data.bios()) + " or in any of your games folders, then look for new games. Only some systems need them."));
    for (const auto& file : biosFiles(window.data)) {
        auto row = action(file.name, {}, {}, file.stateName());
        row.detail = (file.system + (file.description.isEmpty() ? "" : " · " + file.description)).toStdString();
        row.danger = file.state == BiosFile::State::Required;
        row.marked = file.state == BiosFile::State::Found;
        page.rows.push_back(std::move(row));
    }
    return page;
}

// Controls

BigScreen::Page BigScreen::controlsPage(Surface on) {
    auto& settings = window.settings;
    Page page {.title = "Controls"};
    page.rows.push_back(heading("Who plays with what"));
    const auto player = [&](const QString& name, const QString& automatic, std::optional<int> now, std::function<void(std::optional<int>)> set) {
        Choices all;
        if (!automatic.isEmpty()) all.emplace_back(QVariant(), automatic);
        for (int i = 0; i < Controls::PLAYERS; i++) all.emplace_back(i, QString("Player %1").arg(i + 1));
        all.emplace_back(Controls::NOBODY, "Not used");
        page.rows.push_back(choice(on, name, all, now ? QVariant(*now) : QVariant(), [this, set = std::move(set)](const QVariant& chosen) {
            set(chosen.isValid() ? std::optional(chosen.toInt()) : std::nullopt);
            window.updateControls();
        }));
    };
    for (const auto& pad : window.gamepads) {
        const auto id = QString::fromStdString(pad.key);
        const auto own = settings.playerOf(id);
        player(QString::fromStdString(pad.name) + (pad.number > 1 ? QString(" (%1)").arg(pad.number) : QString()),
               own ? QString("Automatic") : pad.player < 0 ? QString("Automatic: not used") : QString("Automatic: player %1").arg(pad.player + 1), own,
               [this, id](std::optional<int> chosen) { window.settings.setPlayerOf(id, chosen); });
    }
    player("Keyboard", {}, settings.keyboardPlayer(), [this](std::optional<int> chosen) { window.settings.setKeyboardPlayer(chosen.value_or(0)); });

    page.rows.push_back(heading("Buttons in games"));
    QStringList kinds;
    for (const auto& pad : window.gamepads) {
        const auto id = QString::fromStdString(pad.id), name = QString::fromStdString(pad.name);
        if (kinds.contains(id)) continue;
        kinds << id;
        page.rows.push_back(link(name, [this, on, id, name] { open(on, [this, on, id, name] { return buttonsPage(id, name, on); }); }, "controls"));
    }
    page.rows.push_back(link("Keyboard", [this, on] { open(on, [this, on] { return buttonsPage({}, "Keyboard", on); }); }, "controls"));

    page.rows.push_back(heading("Rumble"));
    page.rows.push_back(toggle(on, "Rumble", settings.rumble(), [this](bool now) {
        window.settings.setRumble(now);
        window.updatePlay();
    }));
    auto strength = slider("Strength", settings.rumbleStrength(), [this](int value) {
        window.settings.setRumbleStrength(value);
        window.updatePlay();
    });
    strength.disabled = !settings.rumble();
    page.rows.push_back(std::move(strength));

    if (!window.hasTouch) return page;
    page.rows.push_back(heading("Touch controls"));
    const auto touch = [&](const QString& name, bool now, bool enabled, void (Settings::*set)(bool)) {
        auto row = toggle(on, name, now, [this, set](bool chosen) {
            (window.settings.*set)(chosen);
            window.updatePlay();
        });
        row.disabled = !enabled;
        page.rows.push_back(std::move(row));
    };
    touch("Show them when the screen is touched", settings.touchControls(), true, &Settings::setTouchControls);
    touch(text("settings_title_fast_forward_button"), settings.touchFastForward(), settings.touchControls(), &Settings::setTouchFastForward);
    touch(text("settings_title_turbo_button"), settings.touchTurbo(), settings.touchControls(), &Settings::setTouchTurbo);
    return page;
}

BigScreen::Page BigScreen::buttonsPage(const QString& gamepad, const QString& name, Surface on) {
    const bool keyboard = gamepad.isEmpty();
    const auto bindings = keyboard ? window.settings.keyboard() : window.settings.gamepad(gamepad);
    Page page {.title = name.toStdString(), .subtitle = "Buttons in games", .optionsText = "Leave empty"};
    const auto add = [&](const std::vector<ControlSection>& sections) {
        for (const auto& section : sections) {
            bool first = true;
            for (const auto& row : section.rows) {
                const auto does = keyboard ? row.key : row.button;
                if (!does || !row.used) continue;
                if (std::exchange(first, false)) page.rows.push_back(heading(section.title));
                QStringList codes;
                for (const int code : bindings.of(*does)) codes << written(keyboard, code);
                const auto title = fullName(*does, row.name);
                auto line = action(title, [this, gamepad, does = *does, title] { waitForButton(gamepad, does, title); }, {}, codes.isEmpty() ? QString("None") : codes.join(", "));
                line.options = [this, on, gamepad, does = *does] {
                    auto now = gamepad.isEmpty() ? window.settings.keyboard() : window.settings.gamepad(gamepad);
                    now.codes[size_t(does)].clear();
                    gamepad.isEmpty() ? window.settings.setKeyboard(now) : window.settings.setGamepad(gamepad, now);
                    window.updateControls();
                    show(on);
                };
                page.rows.push_back(std::move(line));
            }
        }
    };
    add(buttonSections(window.playingSystem));
    add(shortcutSections());
    page.rows.push_back(heading(""));
    page.rows.push_back(action(keyboard ? "Reset keyboard" : "Reset gamepad", [this, on, gamepad, name] {
        ask("Reset " + name + "?", "Every button goes back to its default.", "Reset", [this, on, gamepad] {
            gamepad.isEmpty() ? window.settings.setKeyboard(defaultKeys()) : window.settings.setGamepad(gamepad, defaultButtons());
            window.updateControls();
            show(on);
        });
    }));
    return page;
}

void BigScreen::waitForButton(const QString& gamepad, Action action, const QString& name) {
    listening = Listening {gamepad, action, name};
    listeningEnds.start();
    wait(gamepad.isEmpty() ? "Press the key for " + name + "\n\nEsc leaves it as it was." : "Press the gamepad's button for " + name + ", or move its stick.\n\nAfter a few seconds it stays as it was.",
         {}, [this] { endListening(); });
    if (!gamepad.isEmpty()) window.player->listenTo(gamepad.toStdString());
}

void BigScreen::gamepadPressed(int code) { if (listening && !listening->gamepad.isEmpty()) chooseButton(code); }

void BigScreen::chooseButton(int code) {
    const auto [gamepad, action, name] = *listening;
    const bool keyboard = gamepad.isEmpty();
    auto bindings = keyboard ? window.settings.keyboard() : window.settings.gamepad(gamepad);
    bindings.codes[size_t(action)].clear();
    const auto* loser = bindings.set(action, Bindings::MOST, code);
    const auto lost = loser != nullptr ? fullName(*loser, actionName(*loser)) : QString();
    keyboard ? window.settings.setKeyboard(bindings) : window.settings.setGamepad(gamepad, bindings);
    window.updateControls();
    endListening();
    const auto pressed = written(keyboard, code);
    toast(lost.isEmpty() ? QString("%1 is now %2").arg(pressed, name) : QString("%1 is now %2, and no longer %3").arg(pressed, name, lost));
}

void BigScreen::endListening() {
    listeningEnds.stop();
    if (!listening) return;
    if (!listening->gamepad.isEmpty()) window.player->listenTo({});
    listening.reset();
    endWait();
    refresh();
}

// Google Drive

BigScreen::Page BigScreen::drivePage(Surface on) {
    auto& drive = window.drive;
    Page page {.title = "Cloud saves"};
    if (!drive.available()) {
        page.rows.push_back(note("This copy of NeoBandit was built without Google Drive."));
        return page;
    }
    const auto last = drive.lastSync().isValid() ? "Last sync: " + QLocale().toString(drive.lastSync().toLocalTime(), QLocale::ShortFormat) : QString("Not synced yet");
    page.rows.push_back(heading("Google Drive"));
    auto account = action(drive.linking() ? "Cancel" : drive.linked() ? "Unlink" : "Link", [this] {
        auto& drive = window.drive;
        if (drive.syncing()) return;
        if (drive.linking()) drive.cancelLink();
        else if (!drive.linked()) window.linkDrive();
        else return ask("Unlink", "Stop syncing with Google Drive on this computer?\n\nNo save is deleted, here or there, and your other devices stay linked.", "Unlink", [this] {
            window.drive.unlink();
            refresh();
        });
        refresh();
    });
    account.detail = (drive.linking() ? QString("Answer Google's question in your browser. It needs a mouse or a keyboard.") :
                      drive.linked() ? "Linked" + (drive.account().isEmpty() ? QString() : " to " + drive.account()) : QString("Your saves, on every device linked to the same account. It opens your browser.")).toStdString();
    account.disabled = drive.syncing();
    page.rows.push_back(std::move(account));
    auto now = action("Sync now", [this] { window.syncDrive(nullptr, true); });
    now.detail = (drive.syncing() ? window.driveAll > 0 ? QString("Syncing: %1 of %2").arg(window.driveDone).arg(window.driveAll) : QString("Syncing...") : last).toStdString();
    now.disabled = !drive.linked() || drive.syncing() || drive.linking();
    page.rows.push_back(std::move(now));
    auto always = toggle(on, text("settings_save_sync_enable_auto"), window.settings.autoSync(), [this](bool chosen) { window.settings.setAutoSync(chosen); });
    always.detail = "When the app starts, and before and after each game.";
    page.rows.push_back(std::move(always));
    page.rows.push_back(link(text("settings_save_sync_include_states"), [this, on] { open(on, [this, on] { return statesSyncPage(on); }); }));
    page.rows.push_back(note("When a game was played on two devices without a sync between them, the newest save wins, and the other one stays next to it, ending in .backup1."));
    return page;
}

BigScreen::Page BigScreen::statesSyncPage(Surface on) {
    Page page {.title = text("settings_save_sync_include_states").toStdString()};
    page.rows.push_back(note(text("settings_save_sync_include_states_description") + ". They only load where the core has the same version."));
    const auto chosen = window.settings.syncedStates();
    for (const bool heavy : {false, true}) {
        const auto offered = systemsWithStates(heavy);
        page.rows.push_back(heading(text(heavy ? "settings_save_sync_heavy_states" : "settings_save_sync_light_states")));
        if (heavy) page.rows.push_back(note(text("settings_save_sync_heavy_states_warning"), true));
        else {
            const bool all = std::ranges::all_of(offered, [&](const auto& id) { return chosen.contains(id); });
            page.rows.push_back(action(text(all ? "settings_save_sync_light_states_all_off" : "settings_save_sync_light_states_all_on"), [this, on, offered, all] {
                auto now = window.settings.syncedStates();
                for (const auto& id : offered) {
                    now.removeAll(id);
                    if (!all) now << id;
                }
                window.settings.setSyncedStates(now);
                show(on);
            }));
        }
        for (const auto& maker : systemsByMaker()) for (const auto* system : maker.systems) {
            const auto id = QString::fromStdString(system->dbName);
            if (!offered.contains(id)) continue;
            page.rows.push_back(toggle(on, systemName(*system), chosen.contains(id), [this, id](bool now) {
                auto all = window.settings.syncedStates();
                all.removeAll(id);
                if (now) all << id;
                window.settings.setSyncedStates(all);
            }));
        }
    }
    return page;
}

// About

BigScreen::Page BigScreen::aboutPage(Surface on) {
    Page page {.title = "About"};
    auto version = action("NeoBandit", {}, {}, QString("Version ") + APP_VERSION);
    version.detail = "A light emulator for many systems. Free software, under the GNU General Public License version 3.";
    page.rows.push_back(std::move(version));
    page.rows.push_back(action("Check for updates", [this] { window.checkForUpdates(true); }));
    page.rows.push_back(link("Emulated systems", [this, on] {
        open(on, [] {
            Page page {.title = "Emulated systems"};
            for (const auto& maker : systemsByMaker()) {
                page.rows.push_back(heading(maker.name));
                for (const auto* system : maker.systems) page.rows.push_back(action(fullSystemName(*system), {}, {}, coreTitle(*system)));
            }
            return page;
        });
    }));
    page.rows.push_back(link("Credits and licenses", [this, on] { open(on, [this] { return creditsPage(); }); }));
    page.rows.push_back(note("Based on Lemuroid, by Filippo Scognamiglio (Swordfish90). The emulators are libretro's cores, by their own authors.\n\n"
                             "Not affiliated with the makers of the systems it emulates. Their names are trademarks of their owners. No games or BIOS files are included."));
    return page;
}

BigScreen::Page BigScreen::creditsPage() {
    Page page {.title = "Credits and licenses"};
    QFile file(":/data/credits.tsv");
    if (!file.open(QIODevice::ReadOnly)) return page;
    for (const auto& line : QString::fromUtf8(file.readAll()).split('\n', Qt::SkipEmptyParts)) {
        if (line.startsWith("# ")) {
            page.rows.push_back(heading(line.mid(2)));
            continue;
        }
        const auto fields = line.split('\t');
        if (fields.size() != 5) continue;
        auto row = action(fields[0], {}, {}, fields[3]);
        row.detail = (fields[1] + (fields[2].isEmpty() ? "" : " · " + fields[2])).toStdString();
        page.rows.push_back(std::move(row));
    }
    return page;
}

} // namespace app
