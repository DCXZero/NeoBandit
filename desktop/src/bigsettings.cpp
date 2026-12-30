// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QGuiApplication>
#include <QLocale>
#include <QRegularExpression>
#include <QSysInfo>
#include <QThreadPool>
#include <QUrl>

#include <algorithm>

#include "aboutdialog.h"
#include "artwork.h"
#include "bigpages.h"
#include "controlspage.h"
#include "coreoptions/coreoptions.h"
#include "coversimport.h"
#include "mainwindow.h"
#include "gamepadpicture.h"
#include "microphone.h"
#include "platform_sdl.h"
#include "saves/saves.h"
#include "texts.h"
#include "theme.h"
#include "translate.h"
#include "graphicsapi.h"

// The settings of the full-screen UI: the same as those of the settings' window, but for what is only the desktop version's.

namespace catalog = lemuroid::catalog;
using bigscreen::Ui;

namespace app {

namespace {


/** In the system's file manager, or its program for that file. */
void openPath(const QString& path) { QDesktopServices::openUrl(QUrl::fromLocalFile(path)); }

QString native(const std::string& path) { return QDir::toNativeSeparators(QString::fromStdString(path)); }

/** A key's or button's name, with words for PlayStation's signs: the font has none. */
QString written(bool keyboard, int code) {
    auto name = codeName(keyboard, code);
    for (const auto& [sign, word] : {std::pair(u'\u2715', later("Cross")), {u'\u25CB', later("Circle")}, {u'\u25A1', later("Square")}, {u'\u25B3', later("Triangle")}}) name.replace(QChar(sign), tl(word));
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
        case 5: return advancedPage(on);
        default: return aboutPage(on);
    }
}

BigScreen::Page BigScreen::allSettingsPage(Surface on) {
    Page page {.title = tls("Settings")};
    // The controls and the core's are in the menu itself.
    const std::pair<int, const char*> all[] = {{0, "settings"}, {1, "games"}, {2, "filter"}, {3, "play"}, {5, "build"}, {6, "credits"}};
    for (const auto& [number, icon] : all) {
        page.rows.push_back(link(QString::fromStdString(categoryPage(number, on).title), [this, number, on] { open(on, [this, number, on] { return categoryPage(number, on); }); }, icon));
    }
    return page;
}

BigScreen::Page BigScreen::generalPage(Surface on) {
    auto& settings = window.settings;
    Page page {.title = tls("General")};
    page.rows.push_back(heading(tl("Appearance")));
    page.rows.push_back(choice(on, tl("Theme"), {{"system", tl("Follow system")}, {"light", text("theme_light")}, {"dark", tl("Dark")}, {"black", tl("OLED Black")}}, settings.theme(), [this](const QVariant& theme) {
        window.settings.setTheme(theme.toString());
        window.updateTheme();
    }));
    Choices names;
    std::vector<QColor> samples;
    if (systemHasAccent()) {
        names.emplace_back("system", tl("Follow system"));
        samples.emplace_back();
    }
    for (const auto& [id, name, sample] : accentColors()) {
        names.emplace_back(id, name);
        samples.push_back(sample);
    }
    auto color = choice(on, tl("Theme color"), names, accentInUse(settings.accentColor()), [this](const QVariant& id) {
        window.settings.setAccentColor(id.toString());
        window.updateTheme();
    });
    for (size_t i = 0; i < samples.size(); i++) if (samples[i].isValid()) color.choices[i].color = bigscreen::solid(samples[i].rgb() & 0xffffff);
    page.rows.push_back(std::move(color));
    auto tint = toggle(on, tl("Background tint"), settings.backgroundTint(), [this](bool now) {
        window.settings.setBackgroundTint(now);
        window.updateTheme();
    });
    tint.detail = text("settings_description_background_tint").toStdString();
    tint.disabled = settings.theme() == "black";
    page.rows.push_back(std::move(tint));
    Choices all {{QString(), tl("Follow system")}};
    for (const auto& [id, name] : languages()) all.emplace_back(id, name);
    page.rows.push_back(choice(on, text("settings_title_language"), all, settings.language(), [this](const QVariant& language) { window.settings.setLanguage(language.toString()); }));
    page.rows.back().detail = tls("The language changes the next time NeoBandit starts.");

    page.rows.push_back(heading(tl("When the app starts")));
    page.rows.push_back(choice(on, tl("Start in"), {{0, bigScreenStarts()[0]}, {1, bigScreenStarts()[1]}, {2, bigScreenStarts()[2]}}, settings.startBigScreen(),
                               [this](const QVariant& when) { window.settings.setStartBigScreen(when.toInt()); }));
    page.rows.push_back(choice(on, tl("Desktop UI start screen"), {{0, tl("All games")}, {1, tl("Favorites")}, {2, tl("Recent")}, {3, tl("Most played")}, {4, tl("Discover")}}, settings.startScreen(),
                               [this](const QVariant& kind) { window.settings.setStartScreen(kind.toInt()); }));
    page.rows.push_back(choice(on, tl("Full screen UI start screen"), {{0, tl("Home")}, {1, tl("All games")}, {2, tl("Favorites")}, {3, tl("Systems")}}, settings.bigScreenTab(),
                               [this](const QVariant& tab) { window.settings.setBigScreenTab(tab.toInt()); }));
    page.rows.push_back(toggle(on, tl("Open last game on launch"), settings.openLastGame(), [this](bool now) { window.settings.setOpenLastGame(now); }));

    page.rows.push_back(heading(tl("Screenshots")));
    const auto setScreenshots = [this, on](const QString& folder) {
        window.settings.setScreenshots(folder);
        window.updatePlay();
        show(on);
    };
    auto folder = link(tl("Folder"), [this, on, setScreenshots] { browse(on, tl("Folder for screenshots"), {}, setScreenshots); });
    folder.detail = QDir::toNativeSeparators(settings.screenshots()).toStdString();
    page.rows.push_back(std::move(folder));
    page.rows.push_back(action(tl("Use the default folder"), [setScreenshots] { setScreenshots({}); }));
    page.rows.push_back(action(tl("Open"), [this] {
        QDir().mkpath(window.settings.screenshots());
        openPath(window.settings.screenshots());
    }));

    page.rows.push_back(heading(tl("Updates")));
    page.rows.push_back(choice(on, tl("Check for updates"), {{0, tl("Never")}, {1, tl("Daily")}, {7, tl("Weekly")}, {30, tl("Monthly")}}, settings.updateDays(), [this](const QVariant& days) { window.settings.setUpdateDays(days.toInt()); }));
    page.rows.push_back(action(tl("Check for updates now"), [this] { window.checkForUpdates(true); }));

    return page;
}

BigScreen::Page BigScreen::advancedPage(Surface on) {
    Page page {.title = text("settings_category_advanced").toStdString()};
    auto rebuild = action(tl("Rebuild the library"), [this] { window.rebuildLibrary(); });
    rebuild.detail = tls("Every game is checked again, which can take a while. Favorites, play time and saves are kept.");
    page.rows.push_back(std::move(rebuild));
    // Not over a running game.
    if (on == Surface::Settings) {
        page.rows.push_back(action(text("settings_title_first_launch_setup"), [this] { window.showSetup(true); }));
        page.rows.back().detail = text("settings_description_first_launch_setup").toStdString();
    }
    auto reset = action(tl("Reset all settings"), [this] {
        ask(tl("Reset all settings"), tl("Set every setting back to its default, the controls and the systems' included?\n\nYour games folders, favorites, play time, saves and covers are kept."), tl("Reset"), [this] {
            window.resetSettings();
            refresh();
        });
    });
    reset.danger = true;
    page.rows.push_back(std::move(reset));
    page.rows.push_back(note(tl("Your controls and every system's settings are reset too."), true));
    return page;
}

BigScreen::Page BigScreen::libraryPage(Surface on) {
    auto& settings = window.settings;
    Page page {.title = tls("Library")};
    page.rows.push_back(heading(tl("Games folders")));
    page.rows.push_back(action(tl("Rescan"), [this] {
        window.rescan();
        toast(tl("Looking for games..."));
    }));
    page.rows.back().detail = text("settings_description_rescan").toStdString();
    for (const auto& folder : settings.gameFolders()) {
        auto row = action(QDir::toNativeSeparators(folder), [this, on, folder] {
            ask(tl("Remove this folder?"), QDir::toNativeSeparators(folder) + "\n\n" + tl("Removing a folder here doesn't delete any file, and favorites and play time are kept."), tl("Remove"), [this, on, folder] {
                auto all = window.settings.gameFolders();
                all.removeAll(folder);
                window.settings.setGameFolders(all);
                window.rescan();
                show(on);
            });
        }, "open", tl("Remove"));
        page.rows.push_back(std::move(row));
    }
    page.rows.push_back(link(tl("Add a folder"), [this, on] {
        browse(on, tl("Choose your games folder"), {}, [this, on](const QString& folder) {
            window.addFolder(folder);
            show(on);
        });
    }));
    page.rows.push_back(note(tl("Games in %1, and in folders inside these, are found too. Those in a folder named after their system (\"PSX\", \"Dreamcast\", \"FBNeo\"...) are always recognized.").arg(native(window.data.roms()))));

    auto bios = link("BIOS", [this, on] { open(on, [this, on] { return biosPage(on); }); });
    bios.detail = text("settings_description_display_bios_info").toStdString();
    page.rows.push_back(std::move(bios));

    page.rows.push_back(heading(tl("Downloads")));
    page.rows.push_back(action(tl("Download all artwork"), [this] {
        window.downloadArtwork();
    }));
    page.rows.push_back(action(tl("Download all cheats"), [this] {
        window.downloadCheats();
    }));

    page.rows.push_back(heading(tl("Artwork")));
    Choices kinds;
    for (const auto& kind : artworks()) kinds.emplace_back(kind.id, tl(kind.name));
    page.rows.push_back(choice(on, tl("Artwork type"), kinds, settings.artwork(), [this](const QVariant& id) {
        window.settings.setArtwork(id.toString());
        window.updateCovers();
    }));
    page.rows.push_back(toggle(on, tl("Download it as games are shown"), settings.downloadCovers(), [this](bool now) {
        window.settings.setDownloadCovers(now);
        window.updateCovers();
    }));
    page.rows.push_back(link(tl("Artwork type per system"), [this, on] { open(on, [this, on] { return systemArtworksPage(on); }); }));

    page.rows.push_back(heading(tl("From other emulators")));
    // A running game would write over them.
    if (on == Surface::Settings) page.rows.push_back(link(tl("Import saves"), [this, on] { browse(on, tl("The other emulator's folder, or a ZIP file"), {FOLDERS, "zip"}, [this](const QString& source) { window.importSaves(source); }); }));
    page.rows.push_back(link(tl("Import RetroArch artwork"), [this, on] { browse(on, tl("Choose RetroArch's folder, or its thumbnails folder"), {}, [this](const QString& folder) { window.importCoversFrom(folder); }); }));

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
    Page page {.title = tls("Video and sound")};
    page.rows.push_back(heading(tl("Picture")));
    Choices filters, qualities, modes, limits;
    for (const auto& [id, name] : videoFilters()) filters.emplace_back(id, name);
    for (int i = 0; i < int(hdQualities().size()); i++) qualities.emplace_back(i, hdQualities()[i]);
    page.rows.push_back(choice(on, tl("Video filter"), filters, settings.filter(), change([](Settings& to, const QVariant& id) { to.setFilter(id.toString()); })));
    page.rows.push_back(link(tl("Video filter per system"), [this, on] { open(on, [this, on] { return systemFiltersPage(on); }); }));
    page.rows.push_back(caution(text("video_filter_warning")));
    page.rows.push_back(choice(on, tl("HD mode quality"), qualities, settings.hdQuality(), change([](Settings& to, const QVariant& quality) { to.setHdQuality(quality.toInt()); })));
    page.rows.push_back(choice(on, text("setting_ppsspp_internal_resolution"), resolutions(), settings.resolution(), [this](const QVariant& resolution) {
        window.settings.setResolution(resolution.toString());
        window.updateResolution();
    }));
    page.rows.back().detail = text("setting_note_internal_resolution").toStdString();
    page.rows.push_back(note(text("setting_description_internal_resolution"), true));
    page.rows.push_back(caution(text(REOPEN)));
    auto immersive = toggle(on, text("settings_title_immersive_mode"), settings.immersive(), [this](bool now) {
        window.settings.setImmersive(now);
        window.updatePlay();
    });
    immersive.detail = text("settings_description_immersive_mode").toStdString();
    page.rows.push_back(std::move(immersive));

    page.rows.push_back(heading(tl("Frame rate")));
    for (const int fps : maxFpsChoices()) limits.emplace_back(fps, maxFpsName(fps));
    for (int i = 0; i < int(fpsModes().size()); i++) modes.emplace_back(i, fpsModes()[i]);
    page.rows.push_back(choice(on, tl("Show FPS"), modes, settings.fpsMode(), change([](Settings& to, const QVariant& mode) { to.setFpsMode(mode.toInt()); })));
    page.rows.push_back(choice(on, tl("Position"), {{false, tl("Top left")}, {true, tl("Top right")}}, settings.fpsOnRight(), change([](Settings& to, const QVariant& right) { to.setFpsOnRight(right.toBool()); })));
    page.rows.push_back(choice(on, tl("Max FPS"), limits, settings.maxFps(), change([](Settings& to, const QVariant& fps) { to.setMaxFps(fps.toInt()); })));
    page.rows.back().detail = tls(UNCAPPED_NOTE);

    page.rows.push_back(heading(tl("Graphics")));
    page.rows.push_back(choice(on, tl("Graphics API"), graphicsApis(), int(settings.graphicsApi()), change([](Settings& to, const QVariant& api) { to.setGraphicsApi(GraphicsApi(api.toInt())); })));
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
    Choices choices {{QString(), tl("Automatic")}};
    for (const auto& name : cards) choices.emplace_back(name, name);
    if (const auto chosen = settings.graphicsCard(); !chosen.isEmpty() && !cards.contains(chosen)) choices.emplace_back(chosen, chosen);
    auto card = choice(on, tl("Graphics card"), choices, settings.graphicsCard(), change([](Settings& to, const QVariant& name) { to.setGraphicsCard(name.toString()); }));
    card.disabled = settings.graphicsApi() == GraphicsApi::OpenGL;
    page.rows.push_back(std::move(card));
    page.rows.push_back(caution(text(REOPEN)));
    page.rows.push_back(note(tl("On battery, Automatic uses the integrated card: it saves power, but heavy games may run slower.")));
    page.rows.push_back(note(tl(NATIVE_NOTE)));

    page.rows.push_back(heading(tl("Sound")));
    page.rows.push_back(slider(tl("Volume"), settings.volume(), [this](int volume) {
        window.settings.setVolume(volume);
        window.updatePlay();
    }));
    Choices inputs {{QString::fromStdString(DEFAULT_MICROPHONE), tl("Follow system")}, {QString::fromStdString(NO_MICROPHONE), tl("Off")}};
    for (const auto& name : microphones()) inputs.emplace_back(QString::fromStdString(name), QString::fromStdString(name));
    const auto chosen = settings.microphone();
    if (std::ranges::none_of(inputs, [&](const auto& input) { return input.first == chosen; })) inputs.emplace_back(chosen, tl("%1 (not connected)").arg(chosen));
    auto microphone = choice(on, tl("Microphone"), inputs, chosen, change([](Settings& to, const QVariant& name) { to.setMicrophone(name.toString()); }));
    microphone.detail = tls("For Nintendo DS games. They only hear it while you hold L2.");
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
    Page page {.title = tls("Games")};
    page.rows.push_back(heading(tl("Window")));
    page.rows.push_back(toggle(on, tl("Start games in full screen"), settings.startFullscreen(), change([](Settings& to, bool now) { to.setStartFullscreen(now); })));
    page.rows.push_back(toggle(on, tl("Pause on focus loss"), settings.pauseInBackground(), change([](Settings& to, bool now) { to.setPauseInBackground(now); })));
    page.rows.push_back(heading(tl("Autosave")));
    auto save = toggle(on, tl("Autosave on exit"), settings.autoSave(), change([](Settings& to, bool now) { to.setAutoSave(now); }));
    save.detail = tls("Games continue from where you left them. What you save inside the game is always kept.");
    page.rows.push_back(std::move(save));
    Choices minutes {{0, tl("Off")}};
    for (int i = 5; i <= 30; i += 5) minutes.emplace_back(i, tl("Every %1 minutes").arg(i));
    page.rows.push_back(choice(on, tl("Autosave while playing"), minutes, settings.autoSaveMinutes(), change([](Settings& to, const QVariant& value) { to.setAutoSaveMinutes(value.toInt()); })));
    if (window.drive.available()) {
        page.rows.push_back(link(tl("Cloud saves"), [this, on] { open(on, [this, on] { return drivePage(on); }); }));
        page.rows.back().detail = text("settings_description_save_sync").toStdString();
    }
    page.rows.push_back(heading(tl("Fast-forward")));
    page.rows.push_back(choice(on, tl("Fast-forward speed"), {{2, "x2"}, {4, "x4"}, {6, "x6"}, {8, "x8"}}, settings.fastForwardSpeed(), change([](Settings& to, const QVariant& speed) { to.setFastForwardSpeed(speed.toInt()); })));
    page.rows.push_back(choice(on, tl("Audio while fast-forwarding"), {{"normal", tl("Normal")}, {"mute", tl("Mute")}, {"lower", tl("Lower volume")}}, settings.fastForwardSound(),
                               change([](Settings& to, const QVariant& sound) { to.setFastForwardSound(sound.toString()); })));
    auto lower = slider(tl("Fast-forward volume"), settings.fastForwardVolume(), change([](Settings& to, int volume) { to.setFastForwardVolume(volume); }));
    lower.disabled = settings.fastForwardSound() != "lower";
    page.rows.push_back(std::move(lower));
    page.rows.push_back(heading(text("about_cores")));
    page.rows.push_back(link(tl("Core settings"), [this, on] {
        open(on, [this, on] {
            auto page = systemsPage(tl("Core settings"), on, [this](const auto& system, Surface where) { return corePage(system, where); });
            addReset(page, tl("Reset every system"), tl("Set the core settings of every system back to their defaults?"), [this] {
                for (const auto& maker : systemsByMaker()) for (const auto* system : maker.systems) resetCore(*system);
            });
            return page;
        });
    }));
    return page;
}

// By system

BigScreen::Page BigScreen::systemsPage(const QString& title, Surface on, const std::function<Page(const catalog::GameSystem&, Surface)>& make) {
    Page page {.title = title.toStdString()};
    for (const auto& maker : systemsByMaker()) {
        page.rows.push_back(heading(tl(maker.name)));
        for (const auto* system : maker.systems) {
            if (system == window.playingSystem) page.start = int(page.rows.size());
            page.rows.push_back(link(systemName(*system), [this, on, system, make] { open(on, [on, system, make] { return make(*system, on); }); }));
        }
    }
    return page;
}

/** Every system with its choice; Default, the first one, is the general one. */
BigScreen::Page BigScreen::choicesPage(const QString& title, Surface on, const Choices& all, const std::function<QString(const QString&)>& now,
                                       const std::function<void(const QString&, const QString&)>& set) {
    Page page {.title = title.toStdString()};
    for (const auto& maker : systemsByMaker()) {
        page.rows.push_back(heading(tl(maker.name)));
        for (const auto* system : maker.systems) {
            if (system == window.playingSystem) page.start = int(page.rows.size());
            const auto id = QString::fromStdString(system->dbName);
            page.rows.push_back(choice(on, systemName(*system), all, now(id), [set, id](const QVariant& chosen) { set(id, chosen.toString()); }));
        }
    }
    return page;
}

BigScreen::Page BigScreen::systemFiltersPage(Surface on) {
    Choices filters {{QString(), tl("Default")}};
    for (const auto& [id, name] : videoFilters()) filters.emplace_back(id, name);
    auto page = choicesPage(tl("Video filter per system"), on, filters, [this](const QString& system) { return window.settings.systemFilter(system); },
                            [this](const QString& system, const QString& filter) {
        window.settings.setSystemFilter(system, filter);
        window.updatePlay();
    });
    page.rows.insert(page.rows.begin(), caution(text("video_filter_warning")));
    if (page.start >= 0) page.start++;
    addReset(page, tl("Reset all video filters"), tl("Set the video filter of every system back to Default?"), [this, on] {
        window.settings.clearSystemFilters();
        window.updatePlay();
        show(on);
    });
    return page;
}

BigScreen::Page BigScreen::systemArtworksPage(Surface on) {
    Choices kinds {{QString(), tl("Default")}};
    for (const auto& kind : artworks()) kinds.emplace_back(kind.id, tl(kind.name));
    auto page = choicesPage(tl("Artwork type per system"), on, kinds, [this](const QString& system) { return window.settings.systemArtwork(system); },
                       [this](const QString& system, const QString& kind) {
        window.settings.setSystemArtwork(system, kind);
        window.updateCovers();
    });
    addReset(page, tl("Reset all artwork types"), tl("Set the artwork type of every system back to Default?"), [this, on] {
        window.settings.clearSystemArtworks();
        window.updateCovers();
        show(on);
    });
    return page;
}

/** Below everything, and it asks first. */
void BigScreen::addReset(Page& page, const QString& name, const QString& question, const std::function<void()>& does) {
    page.rows.push_back(heading(""));
    page.rows.push_back(action(name, [this, name, question, does] { ask(name, question, tl("Reset"), does); }));
}

void BigScreen::changeCore(const catalog::GameSystem& system, const CoreSetting& setting, const std::string& value) {
    const auto& core = system.cores.front().coreId;
    setting.choose(window.settings, value);
    window.player->setOption(core, {setting.setting.key, setting.inCore(window.settings, value)});
}

void BigScreen::resetCore(const catalog::GameSystem& system) {
    if (system.cores.front().coreId == "MELONDS") window.settings.setDsUsername({});
    for (const auto& each : coreSettings(system)) if (!window.settings.coreChoice(each.key).isEmpty()) changeCore(system, each, each.initial);
    for (const auto& each : controllerSettings(system)) {
        each.choose(window.settings, each.kinds.front().first);
        window.player->setController(each.key.toStdString(), each.kinds.front().first.toStdString());
    }
}

BigScreen::Page BigScreen::corePage(const catalog::GameSystem& system, Surface on) {
    const auto& core = system.cores.front().coreId;
    Page page {.title = systemName(system).toStdString(), .subtitle = tls("Core settings")};
    const auto all = coreSettings(system);
    if (!hasCoreSettings(system)) page.rows.push_back(note(tl("It has none.")));
    int section = all.empty() ? 0 : all.front().setting.section;
    const auto cache = lemuroid::saves::shaderCache(core);
    const auto folder = QString::fromStdString(window.data.shaderCache(core));
    const bool busy = window.playingSystem != nullptr && window.playingSystem->cores.front().coreId == core;
    for (const auto& each : all) {
        if (std::exchange(section, each.setting.section) != each.setting.section) page.rows.push_back(heading(""));
        const auto name = each.name();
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
            page.rows.push_back(choice(on, name, choices, QString::fromStdString(current), [this, &system, each](const QVariant& chosen) {
                changeCore(system, each, chosen.toString().toStdString());
            }));
        }
        if (each.setting.description) if (const auto more = text(*each.setting.description); !more.isEmpty()) page.rows.push_back(isDemanding(each.setting) ? note(more, true) : caution(more));
        if (each.setting.needsRestart) page.rows.push_back(caution(text(REOPEN)));
        if (!isCache) continue;
        qint64 size = 0;
        QDirIterator files(folder, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (files.hasNext()) size += files.nextFileInfo().size();
        auto clear = action(tl("Delete the shader cache"), [this, on, folder] {
            if (!QDir(folder).removeRecursively()) tell(tl("The shader cache couldn't be deleted:") + '\n' + QDir::toNativeSeparators(folder));
            show(on);
        }, {}, size > 0 ? QLocale().formattedDataSize(size, 1, QLocale::DataSizeTraditionalFormat) : tl("Empty"));
        clear.disabled = size == 0 || busy;
        page.rows.push_back(std::move(clear));
        if (busy) page.rows.push_back(note(tl("Close the game to delete it.")));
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
        page.rows.push_back(caution(text(REOPEN)));
    }
    if (const auto controllers = controllerSettings(system); !controllers.empty()) {
        page.rows.push_back(heading(text("core_settings_category_controllers")));
        for (const auto& each : controllers) {
            Choices kinds;
            for (const auto& [id, name] : each.kinds) kinds.emplace_back(id, name);
            page.rows.push_back(choice(on, each.name, kinds, each.chosen(window.settings), [this, each](const QVariant& kind) {
                each.choose(window.settings, kind.toString());
                window.player->setController(each.key.toStdString(), kind.toString().toStdString());
            }));
        }
    }
    if (hasCoreSettings(system)) {
        page.rows.push_back(heading(""));
        page.rows.push_back(action(tl("Reset this system"), [this, on, &system] {
            ask(tl("Reset this system"), tl("Set the core settings of %1 back to their defaults?").arg(systemName(system)), tl("Reset"), [this, on, &system] {
                resetCore(system);
                show(on);
            });
        }));
    }
    return page;
}

BigScreen::Page BigScreen::biosPage(Surface on) {
    Page page {.title = "BIOS"};
    page.rows.push_back(note(tl("Put them in %1 or in any of your games folders, then press Refresh. Only some systems need them.").arg(native(window.data.bios()))));
    page.rows.push_back(action(text("bios_check_title"), [this, on] { checkBios(on); }));
    page.rows.back().detail = text("bios_needed_title").toStdString();
    page.rows.push_back(action(tl("Refresh"), [this] {
        window.rescan();
        toast(tl("Looking for games..."));
    }));
    page.rows.push_back(action(tl("Open the BIOS folder"), [this] {
        const auto folder = QString::fromStdString(window.data.bios());
        QDir().mkpath(folder);
        openPath(folder);
    }));
    const auto files = biosFiles(window.data);
    std::string longest;
    for (const auto& file : files) {
        const auto name = file.stateName();
        if (file.state != BiosFile::State::Found && name.size() > QString::fromStdString(longest).size()) longest = name.toStdString();
    }
    if (longest.empty()) longest = tls("Found");
    for (const auto& file : files) {
        const bool found = file.state == BiosFile::State::Found;
        auto row = action(file.name, {}, {}, found ? QString() : file.stateName());
        row.detail = (file.system + (file.description.isEmpty() ? "" : " · " + file.description)).toStdString();
        row.danger = file.state == BiosFile::State::Required;
        row.found = found;
        row.longest = longest;
        page.rows.push_back(std::move(row));
    }
    return page;
}

// Controls

BigScreen::Page BigScreen::controlsPage(Surface on) {
    auto& settings = window.settings;
    Page page {.title = tls("Controls")};
    page.rows.push_back(heading(tl("Who plays with what")));
    if (!window.gamepads.empty()) page.rows.push_back(note(tl("Press a button on a gamepad to see which one it is. Several can be the same player.")));
    const auto player = [&](const QString& name, const QString& automatic, std::optional<int> now, std::function<void(std::optional<int>)> set) {
        Choices all;
        if (!automatic.isEmpty()) all.emplace_back(QVariant(), automatic);
        for (int i = 0; i < Controls::PLAYERS; i++) all.emplace_back(i, tl("Player %1").arg(i + 1));
        all.emplace_back(Controls::NOBODY, tl("Not used"));
        page.rows.push_back(choice(on, name, all, now ? QVariant(*now) : QVariant(), [this, set = std::move(set)](const QVariant& chosen) {
            set(chosen.isValid() ? std::optional(chosen.toInt()) : std::nullopt);
            window.updateControls();
        }));
    };
    for (const auto& pad : window.gamepads) {
        const auto id = QString::fromStdString(pad.key);
        const auto own = settings.playerOf(id);
        player(QString::fromStdString(pad.name) + (pad.number > 1 ? QString(" (%1)").arg(pad.number) : QString()),
               own ? tl("Automatic") : pad.player < 0 ? tl("Automatic: not used") : tl("Automatic: player %1").arg(pad.player + 1), own,
               [this, id](std::optional<int> chosen) { window.settings.setPlayerOf(id, chosen); });
        page.rows.back().device = pad.key;
    }
    // One is just the keyboard.
    const auto& used = window.keyboards.used();
    const bool several = used.size() > 1 || std::ranges::any_of(used, [&](const auto& each) { return settings.playerOf(KEYBOARD_PLAYER + each.id).has_value(); });
    player(several ? tl("Keyboards") : tl("Keyboard"), {}, settings.keyboardPlayer(), [this](std::optional<int> chosen) { window.settings.setKeyboardPlayer(chosen.value_or(0)); });
    if (several) for (const auto& each : used) {
        const auto id = KEYBOARD_PLAYER + each.id;
        player(each.name, tl("As above"), settings.playerOf(id), [this, id](std::optional<int> chosen) { window.settings.setPlayerOf(id, chosen); });
        page.rows.back().device = id.toStdString();
    }

    Choices icons;
    for (const auto& [id, name] : buttonIcons()) icons.emplace_back(id, name);
    page.rows.push_back(choice(on, tl("Button icons"), icons, settings.buttonIcons(), [this](const QVariant& style) {
        window.settings.setButtonIcons(style.toString());
        window.updateControls();
    }));

    page.rows.push_back(heading(tl("Physical controllers")));
    QStringList kinds;
    for (const auto& pad : window.gamepads) {
        const auto id = QString::fromStdString(pad.id), name = QString::fromStdString(pad.name);
        if (kinds.contains(id)) continue;
        kinds << id;
        page.rows.push_back(link(name, [this, on, id, name] {
            namesOn = window.playingSystem;
            open(on, [this, on, id, name] { return buttonsPage(id, name, on); });
        }, "controls"));
        auto test = action(tl("Gamepad test"), [this, on, id, name] {
            namesOn = window.playingSystem;
            open(on, [this, on, id, name] { return buttonsPage(id, name, on); });
            window.player->withBigScreen([](Ui& ui) { ui.testGamepad(); });
        }, "check-light");
        test.device = pad.key;
        page.rows.push_back(std::move(test));
    }
    page.rows.push_back(link(tl("Keyboard"), [this, on] {
        namesOn = window.playingSystem;
        open(on, [this, on] { return buttonsPage({}, tl("Keyboard"), on); });
    }, "controls"));

    page.rows.push_back(heading(tl("Rumble")));
    page.rows.push_back(toggle(on, tl("Rumble"), settings.rumble(), [this](bool now) {
        window.settings.setRumble(now);
        window.updatePlay();
    }));
    auto strength = slider(tl("Rumble strength"), settings.rumbleStrength(), [this](int value) {
        window.settings.setRumbleStrength(value);
        window.updatePlay();
    });
    strength.disabled = !settings.rumble();
    page.rows.push_back(std::move(strength));

    if (!window.hasTouch) return page;
    page.rows.push_back(heading(tl("Touch controls")));
    const auto touch = [&](const QString& name, bool now, bool enabled, void (Settings::*set)(bool)) {
        auto row = toggle(on, name, now, [this, set](bool chosen) {
            (window.settings.*set)(chosen);
            window.updatePlay();
        });
        row.disabled = !enabled;
        page.rows.push_back(std::move(row));
    };
    touch(tl("Show them when the screen is touched"), settings.touchControls(), true, &Settings::setTouchControls);
    touch(text("settings_title_fast_forward_button"), settings.touchFastForward(), settings.touchControls(), &Settings::setTouchFastForward);
    touch(text("settings_title_turbo_button"), settings.touchTurbo(), settings.touchControls(), &Settings::setTouchTurbo);
    return page;
}

BigScreen::Page BigScreen::buttonsPage(const QString& gamepad, const QString& name, Surface on) {
    const bool keyboard = gamepad.isEmpty();
    const auto bindings = keyboard ? window.settings.keyboard() : window.settings.gamepad(gamepad);
    Page page {.title = name.toStdString(), .subtitle = tls("Buttons in games"), .optionsText = tls("Options")};
    if (!keyboard) {
        bigscreen::GamepadView view {.id = gamepad.toStdString(), .shapes = gamepadShapes()};
        const auto labels = faceLabels(namesOn, bindings);
        for (size_t i = 0; i < labels.size(); i++) view.labels[i] = gamepadLabel(labels[i]);
        view.connected = std::ranges::find(window.gamepads, view.id, &Controls::Gamepad::id) != window.gamepads.end();
        page.gamepad = std::move(view);
        auto test = action(tl("Gamepad test"), [this] { window.player->withBigScreen([](Ui& ui) { ui.testGamepad(); }); }, "controls");
        test.disabled = !page.gamepad->connected;
        page.rows.push_back(std::move(test));
    }
    Choices consoles {{QString(), tl("Any console")}};
    for (const auto& maker : systemsByMaker()) for (const auto* system : maker.systems) consoles.emplace_back(QString::fromStdString(system->id), systemName(*system));
    page.rows.push_back(choice(on, tl("Names as on"), consoles, namesOn != nullptr ? QString::fromStdString(namesOn->id) : QString(),
                               [this](const QVariant& id) { namesOn = catalog::findSystemById(id.toString().toStdString()); }));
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
                auto line = action(title, [this, gamepad, does = *does, title] { waitForButton(gamepad, does, title, false); }, {}, codes.isEmpty() ? text("value_mupen64plus_mupen64plus_pak1_none") : codes.join(", "));
                if (!keyboard) line.codes = bindings.of(*does);
                line.options = [this, on, gamepad, does = *does, title] {
                    open(Surface::Popup, [this, on, gamepad, does, title] {
                        return Page {.title = title.toStdString(), .rows = {action(tl("Add another"), [this, gamepad, does, title] {
                            close(Surface::Popup);
                            waitForButton(gamepad, does, title, true);
                        }), action(tl("Leave empty"), [this, on, gamepad, does] {
                            close(Surface::Popup);
                            auto now = gamepad.isEmpty() ? window.settings.keyboard() : window.settings.gamepad(gamepad);
                            now.codes[size_t(does)].clear();
                            gamepad.isEmpty() ? window.settings.setKeyboard(now) : window.settings.setGamepad(gamepad, now);
                            window.updateControls();
                            show(on);
                        })}};
                    });
                };
                page.rows.push_back(std::move(line));
            }
        }
    };
    add(buttonSections(namesOn));
    add(shortcutSections());
    page.rows.push_back(heading(""));
    page.rows.push_back(action(keyboard ? tl("Reset keyboard") : tl("Reset gamepad"), [this, on, gamepad, name] {
        ask(tl("Reset %1?").arg(name), tl("Every button goes back to its default."), tl("Reset"), [this, on, gamepad] {
            gamepad.isEmpty() ? window.settings.setKeyboard(defaultKeys()) : window.settings.setGamepad(gamepad, defaultButtons());
            window.updateControls();
            show(on);
        });
    }));
    return page;
}

void BigScreen::waitForButton(const QString& gamepad, Action action, const QString& name, bool another) {
    listening = Listening {gamepad, action, name, another};
    listeningEnds.start();
    wait(gamepad.isEmpty() ? tl("Press the key for %1").arg(name) + "\n\n" + tl("Esc leaves it as it was.") : tl("Press the gamepad's button for %1, or move its stick.").arg(name) + "\n\n" + tl("After a few seconds it stays as it was."),
         {}, [this] { endListening(); });
    if (!gamepad.isEmpty()) window.player->listenTo(gamepad.toStdString());
}

void BigScreen::keyboardUsed(const QString& id) {
    if (on && !id.isEmpty()) window.player->withBigScreen([id = (KEYBOARD_PLAYER + id).toStdString()](Ui& ui) { ui.deviceUsed(id); });
}

void BigScreen::gamepadPressed(int code) { if (listening && !listening->gamepad.isEmpty()) chooseButton(code); }

void BigScreen::chooseButton(int code) {
    const auto [gamepad, action, name, another] = *listening;
    const bool keyboard = gamepad.isEmpty();
    auto bindings = keyboard ? window.settings.keyboard() : window.settings.gamepad(gamepad);
    if (!another) bindings.codes[size_t(action)].clear();
    const auto* loser = bindings.set(action, Bindings::MOST, code);
    const auto lost = loser != nullptr ? fullName(*loser, actionName(*loser)) : QString();
    keyboard ? window.settings.setKeyboard(bindings) : window.settings.setGamepad(gamepad, bindings);
    window.updateControls();
    endListening();
    const auto pressed = written(keyboard, code);
    toast(lost.isEmpty() ? tl("%1 is now %2").arg(pressed, name) : tl("%1 is now %2, and no longer %3").arg(pressed, name, lost));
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
    Page page {.title = tls("Cloud saves")};
    if (!drive.available()) {
        page.rows.push_back(note(tl("This copy of NeoBandit was built without Google Drive.")));
        return page;
    }
    const auto last = drive.lastSync().isValid() ? tl("Last sync: %1").arg(QLocale().toString(drive.lastSync().toLocalTime(), QLocale::ShortFormat)) : tl("Not synced yet");
    page.rows.push_back(heading("Google Drive"));
    auto account = action(drive.linking() ? tl("Cancel") : drive.linked() ? tl("Unlink") : tl("Link"), [this] {
        auto& drive = window.drive;
        if (drive.syncing()) return;
        if (drive.linking()) drive.cancelLink();
        else if (!drive.linked()) window.linkDrive();
        else return ask(tl("Unlink"), tl("Stop syncing with Google Drive on this computer?\n\nNo save is deleted, here or there, and your other devices stay linked."), tl("Unlink"), [this] {
            window.drive.unlink();
            refresh();
        });
        refresh();
    });
    account.detail = (drive.linking() ? QString(tl("Answer Google's question in your browser. It needs a mouse or a keyboard.")) :
                      drive.linked() ? (drive.account().isEmpty() ? tl("Linked") : tl("Linked to %1").arg(drive.account())) : tl("Your saves, on every device linked to the same account. It opens your browser.")).toStdString();
    account.disabled = drive.syncing();
    page.rows.push_back(std::move(account));
    auto now = action(tl("Sync now"), [this] { window.syncDrive(nullptr, true); });
    now.detail = (drive.syncing() ? window.driveAll > 0 ? tl("Syncing: %1 of %2").arg(window.driveDone).arg(window.driveAll) : tl("Syncing...") : last).toStdString();
    now.disabled = !drive.linked() || drive.syncing() || drive.linking();
    page.rows.push_back(std::move(now));
    auto always = toggle(on, text("settings_save_sync_enable_auto"), window.settings.autoSync(), [this](bool chosen) { window.settings.setAutoSync(chosen); });
    always.detail = tls("When the app starts, and before and after each game.");
    page.rows.push_back(std::move(always));
    page.rows.push_back(link(text("settings_save_sync_include_states"), [this, on] { open(on, [this, on] { return statesSyncPage(on); }); }));
    page.rows.push_back(note(tl("When a game was played on two devices without a sync between them, the newest save wins, and the other one stays next to it, ending in .backup1.")));
    return page;
}

BigScreen::Page BigScreen::statesSyncPage(Surface on) {
    Page page {.title = text("settings_save_sync_include_states").toStdString()};
    page.rows.push_back(note(text("settings_save_sync_include_states_description") + ". " + tl("They only load where the core has the same version.")));
    const auto chosen = window.settings.syncedStates();
    for (const bool heavy : {false, true}) {
        const auto offered = systemsWithStates(heavy);
        page.rows.push_back(heading(text(heavy ? "settings_save_sync_heavy_states" : "settings_save_sync_light_states")));
        if (heavy) page.rows.push_back(caution(text("settings_save_sync_heavy_states_warning")));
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
    Page page {.title = tls("About")};
    page.rows.push_back(link("NeoBandit", [this] { open(Surface::Popup, [this] { return aboutApp(); }); }, {}, tl("Version %1").arg(APP_VERSION)));
    page.rows.back().detail = text("settings_description_about").toStdString();
    page.rows.push_back(heading(tl("&Help").remove(QRegularExpression("\\(&.\\)|&"))));
    page.rows.push_back(action("Wiki", [] { QDesktopServices::openUrl(QUrl(WIKI)); }));
    page.rows.back().detail = text("about_wiki_description").toStdString();
    page.rows.push_back(action(text("about_report_problem"), [] { QDesktopServices::openUrl(QUrl(PROBLEMS_PAGE)); }));
    page.rows.back().detail = text("about_report_problem_description").toStdString();
    page.rows.push_back(action(tl("Copy version info"), [this] {
        QGuiApplication::clipboard()->setText(versionReport());
        toast(tl("Copied"));
    }));
    page.rows.push_back(link(tl("Show the &log").remove('&'), [this] { open(Surface::Popup, [this] { return logPage(); }); }));
    page.rows.push_back(action(tl("Check for updates"), [this] { window.checkForUpdates(true); }));
    page.rows.push_back(link(tl("Emulated systems"), [this, on] {
        open(on, [this] {
            Page page {.title = tls("Emulated systems")};
            for (const auto& maker : systemsByMaker()) {
                page.rows.push_back(heading(tl(maker.name)));
                for (const auto* system : maker.systems) {
                    // Its games folder.
                    page.rows.push_back(action(fullSystemName(*system), [path = QString::fromStdString(window.data.roms(*system))] {
                        QDir().mkpath(path);
                        openPath(path);
                    }, "open", coreTitle(*system)));
                }
            }
            return page;
        });
    }));
    return page;
}

/** As the window's About. */
BigScreen::Page BigScreen::aboutApp() {
    Page page {.title = "NeoBandit", .subtitle = versionLine().toStdString(), .picture = "app", .dialog = true};
    page.rows.push_back(note(text("about_description")));
    page.rows.back().strong = true;
    page.rows.push_back(note(text("about_features")));
    page.rows.push_back(note(text("about_disclaimer")));
    page.rows.push_back(action(text("about_website"), [] { QDesktopServices::openUrl(QUrl(WEBSITE)); }, "website"));
    page.rows.push_back(action("GitHub", [] { QDesktopServices::openUrl(QUrl(PROJECT_PAGE)); }, "source"));
    page.rows.push_back(action(tl("Credits"), [this] { open(Surface::Popup, [this] { return creditsPage(); }); }, "credits"));
    page.rows.push_back(action(tl("License"), [this] { open(Surface::Popup, [this] { return licensePage(); }); }, "license"));
    return page;
}

/** Its lines are cut for another width: only its paragraphs and lists stay. */
void BigScreen::addText(Page& page, const QString& text) {
    static const QRegularExpression empty("\\n\\s*\\n");
    for (const auto& paragraph : text.split(empty, Qt::SkipEmptyParts)) {
        auto line = paragraph.trimmed().replace("\n- ", "\r- ").replace('\n', ' ');
        QStringList parts;
        for (const auto& part : line.split('\r')) parts << part.simplified();
        line = parts.join('\n');
        if (!line.isEmpty()) page.rows.push_back(note(line));
    }
}

BigScreen::Page BigScreen::creditsPage() {
    Page page {.title = tls("Credits")};
    QFile file(":/data/credits.tsv");
    if (!file.open(QIODevice::ReadOnly)) return page;
    for (const auto& line : QString::fromUtf8(file.readAll()).split('\n', Qt::SkipEmptyParts)) {
        if (line.startsWith("# ")) {
            page.rows.push_back(heading(line.mid(2)));
            continue;
        }
        const auto fields = line.split('\t');
        if (fields.size() != 5) continue;
        auto row = action(fields[0], [page = fields[4]] { if (!page.isEmpty()) QDesktopServices::openUrl(QUrl(page)); }, {}, fields[3]);
        row.detail = (fields[1] + (fields[2].isEmpty() ? "" : " · " + fields[2])).toStdString();
        page.rows.push_back(std::move(row));
    }
    return page;
}

BigScreen::Page BigScreen::licensePage() {
    Page page {.title = tls("License"), .subtitle = "NeoBandit"};
    page.rows.push_back(link(tl("Third-party licenses"), [this] { open(Surface::Popup, [this] { return othersLicensesPage(); }); }));
    QFile file(":/data/COPYING");
    if (file.open(QIODevice::ReadOnly)) addText(page, QString::fromUtf8(file.readAll()));
    return page;
}

/** Each project's is a page: the file is long. */
BigScreen::Page BigScreen::othersLicensesPage() {
    Page page {.title = tls("Third-party licenses")};
    QFile file(othersLicenses());
    if (!file.open(QIODevice::ReadOnly)) return page;
    const auto all = QString::fromUtf8(file.readAll()).remove('\r');
    // Titles have a line of these over and under them, and the projects' names are between hyphens.
    static const QRegularExpression parts("\\n={100}\\n([^\\n]+)\\n={100}\\n|(?<=\\n\\n)\\n--- ([^\\n]+) ---\\n");
    QString title;
    qsizetype start = 0;
    const auto end = [&](qsizetype at) {
        const auto text = all.mid(start, at - start);
        if (title.isEmpty()) return addText(page, text);
        // What's before the projects of a part, if anything.
        if (text.trimmed().isEmpty()) return;
        page.rows.push_back(link(title, [this, title = title, text] {
            open(Surface::Popup, [title, text] {
                Page page {.title = title.toStdString()};
                addText(page, text);
                return page;
            });
        }));
    };
    for (const auto& match : parts.globalMatch(all)) {
        end(match.capturedStart());
        start = match.capturedEnd();
        title = match.captured(2);
        if (const auto part = match.captured(1); !part.isEmpty()) page.rows.push_back(heading(title = part));
    }
    end(all.size());
    return page;
}

/** What to look at when something goes wrong: what's newest is first. */
BigScreen::Page BigScreen::logPage() {
    constexpr int MOST_LINES = 200;
    Page page {.title = tl("Show the &log").remove('&').toStdString()};
    const auto path = QString::fromStdString(window.data.logFile());
    page.rows.push_back(action(tl("Show in its folder"), [path] { showInFolder(path); }, "open"));
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return page;
    auto lines = QString::fromUtf8(file.readAll()).split('\n', Qt::SkipEmptyParts);
    if (lines.size() > MOST_LINES) lines = lines.last(MOST_LINES);
    std::ranges::reverse(lines);
    for (const auto& line : lines) page.rows.push_back(note(line.trimmed()));
    return page;
}

} // namespace app
