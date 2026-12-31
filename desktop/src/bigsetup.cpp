// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "bigpages.h"
#include "coversimport.h"
#include "mainwindow.h"
#include "setup.h"
#include "texts.h"
#include "theme.h"
#include "translate.h"

namespace app {

using bigscreen::Page;
using bigscreen::Row;
using Part = Row::Part;

void BigScreen::showSetup(bool again) {
    if (!whole || setup) return;
    setup = Setup {0, again};
    open(Surface::Popup, [this] { return setupPage(); }, [this] {
        // Closed by mistake it would be over. Opened by the user, nothing is lost.
        if (setup->step > 0) goToSetup(setup->step - 1);
        else if (setup->again) endSetup(false);
    });
    levels(Surface::Popup).back().ofGame = false;
}

void BigScreen::goToSetup(int step) {
    if (!setup) return;
    if (step == SETUP_STEPS) return endSetup(true);
    setup->step = step;
    // Under what was asked on the way.
    show(Surface::Popup);
}

void BigScreen::endSetup(bool whole) {
    setup.reset();
    close(Surface::Popup);
    window.settings.setSetupDone(true);
    if (!whole) return;
    // Games may have been copied meanwhile.
    window.rescan();
    // Not back to the settings it was opened from.
    goToStart();
}

BigScreen::Page BigScreen::setupPage() {
    if (!setup) return {};
    auto& settings = window.settings;
    const auto step = SetupStep(setup->step);
    const auto texts = setupTexts(step, window.library);
    Page page {.title = texts.title.toStdString(), .subtitle = texts.text.toStdString(), .cards = true};
    page.setup = bigscreen::Setup {setup->step, SETUP_STEPS, setup->step > 0 || setup->again};
    const auto add = [&](Part part, const QString& name, std::function<void()> does) -> Row& {
        auto row = action(name, std::move(does));
        row.part = part;
        page.rows.push_back(std::move(row));
        return page.rows.back();
    };
    const auto forward = [this, now = setup->step] { goToSetup(now + 1); };
    bool asks = false;
    // What there is to do comes first: the one that's chosen, of those to choose from.
    page.start = 0;
    switch (step) {
        case SetupStep::Theme: {
            for (const auto& theme : setupThemes()) {
                auto& row = add(Part::Card, theme.name, [this, id = theme.id] {
                    window.settings.setTheme(id);
                    window.updateTheme();
                    show(Surface::Popup);
                });
                row.marked = theme.id == settings.theme();
                if (row.marked) page.start = int(page.rows.size()) - 1;
                for (const auto color : {theme.page, theme.panel, theme.text}) row.colors.push_back(bigscreen::solid(color & 0xffffff));
            }
            const auto now = accentInUse(settings.accentColor());
            const auto swatch = [&](const QString& id, const QString& name, const QColor& sample) {
                auto& row = add(Part::Color, name, [this, id] {
                    window.settings.setAccentColor(id);
                    window.updateTheme();
                    show(Surface::Popup);
                });
                row.marked = id == now;
                row.colors = {bigscreen::solid(sample.rgb() & 0xffffff)};
            };
            for (const auto& [id, _, sample] : accentColors()) swatch(id, {}, sample);
            if (systemHasAccent()) swatch("system", tl("Follow system"), systemAccentSample());
            auto& tint = add(Part::Switch, tl("Background tint"), [this] {
                window.settings.setBackgroundTint(!window.settings.backgroundTint());
                window.updateTheme();
                show(Surface::Popup);
            });
            tint.marked = settings.backgroundTint();
            tint.disabled = settings.theme() == "black";
            break;
        }
        case SetupStep::Games:
            asks = true;
            add(Part::Primary, text("main_folder_lost_action"), [this, forward] {
                browse(Surface::Popup, text("setup_games_title"), {}, [this, forward](const QString& folder) {
                    window.addFolder(folder);
                    forward();
                });
            });
            add(Part::Button, text("home_roms_main_action"), forward);
            break;
        case SetupStep::Filter:
            for (const auto& filter : setupFilters()) {
                auto& row = add(Part::Card, filter.name, [this, id = filter.id] {
                    window.settings.setFilter(id);
                    window.updatePlay();
                    show(Surface::Popup);
                });
                row.detail = filter.about.toStdString();
                row.picture = "setup:" + filter.id.toStdString();
                row.marked = filter.id == settings.filter();
                if (row.marked) page.start = int(page.rows.size()) - 1;
            }
            break;
        case SetupStep::Saves: {
            asks = true;
            const auto retroArch = retroArchFolder({"saves", "states"});
            const auto import = [this, forward](const QString& source) { window.importSaves(source, forward); };
            if (!retroArch.isEmpty()) add(Part::Primary, text("setup_saves_retroarch"), [import, retroArch] { import(retroArch); });
            add(retroArch.isEmpty() ? Part::Primary : Part::Button, text("main_folder_lost_action"),
                [this, import] { browse(Surface::Popup, tl("The other emulator's folder, or a ZIP file"), {FOLDERS, "zip"}, import); });
            break;
        }
        case SetupStep::Ready: {
            window.findSetupBios();
            const auto missing = window.setupBios ? missingBiosText(*window.setupBios) : QString();
            if (missing.isEmpty()) break;
            auto& row = add(Part::Notice, text("bios_needed_which"), [this] { showNeededBios(Surface::Popup, *window.setupBios); });
            row.value = text("bios_needed_title").toStdString();
            row.detail = missing.toStdString();
            break;
        }
    }
    if (setup->step > 0) add(Part::Previous, text("back"), [this] { goBack(Surface::Popup); });
    const bool last = step == SetupStep::Ready;
    add(asks ? Part::Skip : Part::Next, text(last ? "setup_start" : asks ? "skip" : "setup_next"), forward);
    if (last) page.start = int(page.rows.size()) - 1;
    return page;
}

void BigScreen::checkBios(Surface on) {
    window.withNeededBios([this, on](const std::vector<NeededBios>& needed) { showNeededBios(on, needed); });
}

void BigScreen::showNeededBios(Surface on, const std::vector<NeededBios>& needed) {
    if (needed.empty()) return tell(text("bios_check_fine"));
    open(on, [needed] {
        Page page {.title = text("bios_check_title").toStdString()};
        page.rows.push_back(note(neededBiosPlace(needed)));
        std::optional<bool> last;
        for (const auto& one : needed) {
            if (last != one.required) page.rows.push_back(heading(neededBiosTitle(one.required)));
            last = one.required;
            auto row = action(one.file, {});
            row.detail = one.about().toStdString();
            page.rows.push_back(std::move(row));
        }
        return page;
    });
}

} // namespace app
