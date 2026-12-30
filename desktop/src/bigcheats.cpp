// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUrl>

#include <algorithm>

#include "bigpages.h"
#include "mainwindow.h"
#include "texts.h"
#include "translate.h"

// The cheats of the running game, in its menu: the user's and RetroArch's, or FBNeo's own.

using bigscreen::Ui;
using lemuroid::cheats::sameCheat;

namespace app {

namespace {

constexpr qint64 LARGEST_FILE = 4 * 1024 * 1024;

bool contains(const CheatList& list, const lemuroid::cheats::Cheat& cheat) {
    return std::ranges::any_of(list, [&](const auto& other) { return sameCheat(other, cheat); });
}

/** Its first codes, one under another: some have thousands. */
std::string shortCode(const std::string& code) {
    constexpr size_t MOST = 200;
    auto text = code.substr(0, MOST) + (code.size() > MOST ? "..." : "");
    std::ranges::replace(text, '+', '\n');
    return text;
}

} // namespace

void BigScreen::showCheats() { if (overGame()) openCheats(); }

void BigScreen::openCheats() {
    const auto& core = window.playingSystem->cores.front().coreId;
    cheatSearch.clear();
    if (core == "FBNEO") {
        connect(window.player.get(), &Player::options, this, [this](const auto& variables, const auto& values) {
            fbneoCheats = variables;
            fbneoValues = values;
            cheatsReady = true;
            show(Surface::Menu);
        }, Qt::SingleShotConnection);
        cheatsReady = false;
        window.player->askOptions();
        return open(Surface::Menu, [this] { return fbneoPage(); });
    }
    if (!lemuroid::cheats::coreAppliesCheats(core)) return tell(tl("The core of %1 has no cheats.").arg(systemName(*window.playingSystem)));
    if (!cheats) {
        cheats = window.cheatsOfGame();
        cheatsReady = false;
        connect(cheats.get(), &CheatStore::loaded, this, [this] {
            cheatsReady = true;
            cheatsNews.clear();
            refresh();
        });
        connect(cheats.get(), &CheatStore::failed, this, [this](const QString& problem) {
            // Here already, only the database's couldn't be asked for.
            if (cheatsReady) toast(problem);
            cheatsNews = problem;
            refresh();
        });
        connect(cheats.get(), &CheatStore::restored, this, [this](int count) {
            toast(count == 0 ? tl("All of RetroArch's cheats are already here.") : count == 1 ? tl("Restored 1 cheat.") : tl("Restored %1 cheats.").arg(count));
            refresh();
        });
    }
    cheatsNews = tl("Looking for cheats...");
    open(Surface::Menu, [this] { return cheatsPage(); });
    cheats->load();
}

void BigScreen::sendCheats() {
    window.sendCheats(*cheats);
    show(Surface::Menu);
}

void BigScreen::changeCheats(CheatList list) {
    if (!cheats->change(std::move(list))) toast(tl("The cheats couldn't be saved. They'll be here until the game is closed."));
    // Deleted ones can't stay on.
    std::erase_if(window.cheatsOn, [this](const auto& cheat) { return !contains(cheats->cheats(), cheat); });
    sendCheats();
}

void BigScreen::deleteCheats(const CheatList& chosen, const std::function<void()>& then) {
    const bool own = std::ranges::any_of(chosen, [](const auto& cheat) { return cheat.custom; });
    const auto what = chosen.size() == 1 ? tl("Delete \"%1\"?").arg(QString::fromStdString(chosen.front().description)) : tl("Delete the %1 selected cheats?").arg(chosen.size());
    ask(tl("Delete"), own ? what : what + '\n' + tl("Restore RetroArch cheats brings back the deleted ones."), tl("Delete"), [this, chosen, then] {
        if (!cheats) return;
        if (then) then();
        changeCheats(lemuroid::cheats::removeCheats(cheats->cheats(), chosen));
    }, own ? tl("Cheats you added or imported can't be restored.") : QString());
}

BigScreen::Row BigScreen::cheatSearchRow() {
    return action(tl("Search"), [this] {
        window.player->withBigScreen([this, now = cheatSearch.toStdString()](Ui& ui) {
            constexpr size_t MOST = 60;
            ui.askText(tls("Search"), now, MOST, [this](const std::string& typed) {
                cheatSearch = QString::fromStdString(typed).trimmed();
                show(Surface::Menu);
            });
        });
    }, "search", cheatSearch);
}

/** The ones that the search leaves: the user's or the database's, those at the top first. */
CheatList BigScreen::cheatsShown(bool own) const {
    CheatList shown;
    for (const auto& cheat : cheats->cheats()) if (cheat.custom == own && QString::fromStdString(cheat.description).contains(cheatSearch, Qt::CaseInsensitive)) shown.push_back(cheat);
    std::ranges::stable_sort(shown, [](const auto& a, const auto& b) { return a.pinned && !b.pinned; });
    return shown;
}

BigScreen::Page BigScreen::cheatsPage() {
    Page page {.title = tls("Cheats"), .subtitle = window.playingTitle.toStdString(), .optionsText = tls("Options"), .wide = true};
    if (!cheats) return page;
    if (!cheatsReady) {
        page.rows.push_back(note(cheatsNews));
        page.rows.back().busy = cheatsNews == tl("Looking for cheats...");
        if (!page.rows.back().busy) page.rows.push_back(action(tl("Try again"), [this] {
            if (!cheats) return;
            cheatsNews = tl("Looking for cheats...");
            show(Surface::Menu);
            cheats->load();
        }));
        return page;
    }
    // Beside the list where there's room, else above it.
    page.rows.push_back(note(text("cheats_warning"), true));
    const auto& list = cheats->cheats();
    if (!list.empty()) {
        page.rows.push_back(cheatSearchRow());
        page.rows.push_back(link(tl("Select"), [this] {
            cheatsSelected.clear();
            open(Surface::Menu, [this] { return selectCheatsPage(); });
        }, "check-light"));
    }
    page.rows.push_back(link(tl("Add cheat"), [this] { editCheat(std::nullopt); }, "cheats"));
    page.rows.push_back(link(tl("Import cheats"), [this] { browse(Surface::Menu, tl("Import cheats"), {"cht", "cheats", "cheat", "xml"}, [this](const QString& file) { importCheats(file); }); }, "load"));
    if (!list.empty()) page.rows.push_back(link(tl("Export cheats"), [this] { browse(Surface::Menu, tl("Export cheats"), {}, [this](const QString& folder) { exportCheats(folder); }); }, "save"));
    if (cheats->inDatabase()) {
        page.rows.push_back(action(tl("Restore RetroArch cheats"), [this] { if (cheats) cheats->restore(); }, "refresh"));
        page.rows.back().detail = tls("Brings back the database's cheats you deleted. Yours aren't touched.");
    }
    page.rows.push_back(action(tl("Find more on GameHacking.org"), [this] {
        if (window.playingSystem == nullptr) return;
        static const QRegularExpression tags("\\s*[(\\[][^)\\]]*[)\\]]");
        const auto* known = window.library.find(window.playingPath);
        const auto name = QString(known != nullptr ? known->usualTitle : window.playingTitle).remove(tags).trimmed();
        QDesktopServices::openUrl(QUrl("https://duckduckgo.com/?q=" + QString::fromLatin1(QUrl::toPercentEncoding("!ducky site:gamehacking.org " + name + ' ' + systemName(*window.playingSystem)))));
    }, "open"));
    page.rows.push_back(note("RetroArch cheats: libretro's database, CC BY-SA 4.0"));
    for (auto& row : page.rows) row.second = true;
    if (list.empty()) page.rows.push_back(note(tl("No cheats found for this game. You can add your own.")));
    for (const bool own : {true, false}) {
        const auto shown = cheatsShown(own);
        if (shown.empty()) continue;
        page.rows.push_back(heading(own ? tl("Your cheats") : "RetroArch database"));
        if (page.start < 0) page.start = int(page.rows.size());
        for (const auto& cheat : shown) {
            auto row = toggle(Surface::Menu, (cheat.pinned ? "★ " : "") + QString::fromStdString(cheat.description), contains(window.cheatsOn, cheat), [this, cheat](bool now) {
                if (!cheats) return;
                std::erase_if(window.cheatsOn, [&](const auto& other) { return sameCheat(other, cheat); });
                if (now) window.cheatsOn.push_back(cheat);
                window.sendCheats(*cheats);
            });
            row.options = [this, cheat] { open(Surface::Popup, [this, cheat] { return cheatOptionsPage(cheat); }); };
            page.rows.push_back(std::move(row));
        }
    }
    return page;
}

BigScreen::Page BigScreen::cheatOptionsPage(const lemuroid::cheats::Cheat& cheat) {
    Page page {.title = cheat.description, .subtitle = shortCode(cheat.code)};
    const auto item = [&](const QString& name, std::function<void()> does) {
        page.rows.push_back(action(name, [this, does = std::move(does)] {
            close(Surface::Popup);
            if (cheats) does();
        }));
    };
    item(cheat.pinned ? tl("Unpin") : tl("Pin to top"), [this, cheat] { changeCheats(lemuroid::cheats::setPinned(cheats->cheats(), {cheat}, !cheat.pinned)); });
    item(tl("Edit"), [this, cheat] { editCheat(cheat); });
    item(tl("Delete"), [this, cheat] { deleteCheats({cheat}); });
    return page;
}

/** Several at once. */
BigScreen::Page BigScreen::selectCheatsPage() {
    Page page {.title = tls("Select"), .subtitle = tls("Cheats"), .wide = true};
    if (!cheats) return page;
    CheatList shown;
    for (const bool own : {true, false}) for (auto& cheat : cheatsShown(own)) shown.push_back(std::move(cheat));
    const bool all = std::ranges::all_of(shown, [this](const auto& cheat) { return contains(cheatsSelected, cheat); });
    const auto item = [&](const QString& name, const QString& icon, std::function<void()> does) {
        auto row = action(name, [this, does = std::move(does)] { if (cheats) does(); }, icon);
        row.second = true;
        row.disabled = cheatsSelected.empty();
        page.rows.push_back(std::move(row));
    };
    item(all ? tl("Clear") : tl("Select all"), "check-light", [this, all, shown] {
        cheatsSelected = all ? CheatList() : shown;
        show(Surface::Menu);
    });
    page.rows.back().disabled = shown.empty();
    const auto done = [this](CheatList list) {
        close(Surface::Menu, levels(Surface::Menu).size() - 1);
        changeCheats(std::move(list));
    };
    item(tl("Pin to top"), "star", [this, done] { done(lemuroid::cheats::setPinned(cheats->cheats(), cheatsSelected, true)); });
    item(tl("Unpin"), "star-empty", [this, done] { done(lemuroid::cheats::setPinned(cheats->cheats(), cheatsSelected, false)); });
    item(tl("Delete"), "close", [this] { deleteCheats(cheatsSelected, [this] { close(Surface::Menu, levels(Surface::Menu).size() - 1); }); });
    page.rows.back().danger = true;
    if (!shown.empty()) page.start = int(page.rows.size());
    for (const auto& cheat : shown) {
        page.rows.push_back(toggle(Surface::Menu, (cheat.pinned ? "★ " : "") + QString::fromStdString(cheat.description), contains(cheatsSelected, cheat), [this, cheat](bool now) {
            std::erase_if(cheatsSelected, [&](const auto& other) { return sameCheat(other, cheat); });
            if (now) cheatsSelected.push_back(cheat);
        }));
        page.rows.back().check = true;
    }
    return page;
}

void BigScreen::importCheats(const QString& path) {
    if (!cheats) return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return tell(tl("This file can't be read: %1").arg(file.errorString()));
    const auto result = file.size() <= LARGEST_FILE ? lemuroid::cheats::importCheats(file.readAll().toStdString()) : lemuroid::cheats::ImportResult {};
    if (result.cheats.empty()) return tell(tl("No valid cheat codes found in this file."));
    int added = 0;
    auto list = lemuroid::cheats::addImported(cheats->cheats(), result.cheats, added);
    if (added == 0) return tell(tl("No new cheats found in this file."));
    cheatSearch.clear();
    toast((added == 1 ? tl("Imported 1 cheat.") : tl("Imported %1 cheats.").arg(added)) + (result.skipped > 0 ? ' ' + tl("Skipped %1 that aren't valid codes.").arg(result.skipped) : QString()));
    changeCheats(std::move(list));
}

/** Never over another file. */
void BigScreen::exportCheats(const QString& folder) {
    if (!cheats) return;
    const QDir place(folder);
    const QFileInfo name(cheats->fileName());
    auto path = place.filePath(name.fileName());
    for (int i = 2; QFile::exists(path); i++) path = place.filePath(QString("%1 (%2).%3").arg(name.completeBaseName()).arg(i).arg(name.suffix()));
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly) && file.write(QByteArray::fromStdString(lemuroid::cheats::writeCht(cheats->cheats()))) >= 0 && file.commit()) {
        return tell(tl("Cheats exported.") + '\n' + QDir::toNativeSeparators(path));
    }
    tell(tl("The cheats couldn't be exported: %1").arg(file.errorString()));
}

/** Its name, and then its code. Null: a new one. */
void BigScreen::editCheat(const std::optional<lemuroid::cheats::Cheat>& cheat) {
    namespace cheat_ = lemuroid::cheats;
    static constexpr size_t MOST_NAME = cheat_::MAX_DESCRIPTION_LENGTH, MOST_CODE = 4096;
    window.player->withBigScreen([this, cheat](Ui& ui) {
        ui.askText(tls("Name of the cheat"), cheat ? cheat->description : "", MOST_NAME, [this, cheat](const std::string& name) {
            window.player->withBigScreen([this, cheat, name](Ui& ui) {
                ui.askText(tls("Its code, with + between lines"), cheat ? cheat->code : "", std::max(MOST_CODE, cheat ? cheat->code.size() : 0), [this, cheat, name](const std::string& typed) {
                    if (!cheats) return;
                    auto lines = typed;
                    std::ranges::replace(lines, '+', '\n');
                    const auto code = cheat_::codeFromLines(lines);
                    if (code.empty() || !cheat_::isValidCode(code)) return tell(tl("Not a valid cheat code"));
                    auto edited = cheat.value_or(cheat_::Cheat {});
                    if (!cheat) edited.custom = true;
                    edited.code = code;
                    edited.description = cheat_::cleanDescription(name);
                    if (edited.description.empty()) edited.description = cheat_::codeLines(code).front();
                    auto list = cheats->cheats();
                    if (cheat) {
                        for (auto& each : window.cheatsOn) if (cheat_::sameCheat(each, *cheat)) each = edited;
                        list = cheat_::editCheat(list, *cheat, edited);
                    } else {
                        if (contains(list, edited)) return toast(tl("This cheat is already here."));
                        list.push_back(edited);
                        // The new one is seen.
                        cheatSearch.clear();
                    }
                    changeCheats(std::move(list));
                }, '+');
            });
        });
    });
}

BigScreen::Page BigScreen::fbneoPage() {
    namespace fbneo = lemuroid::cheats::fbneo;
    Page page {.title = tls("Cheats"), .subtitle = window.playingTitle.toStdString(), .wide = true};
    if (!cheatsReady) {
        page.rows.push_back(note(tl("Looking for cheats...")));
        page.rows.back().busy = true;
        return page;
    }
    const auto options = fbneo::parseOptions(fbneoCheats);
    page.rows.push_back(options.empty() ? note(tl("FBNeo has no cheats for this game, or they couldn't be downloaded when it started.")) : note(text("cheats_warning"), true));
    constexpr size_t MANY = 8;
    if (options.size() > MANY) page.rows.push_back(cheatSearchRow());
    for (const auto& option : options) {
        const auto name = QString::fromStdString(option.name);
        if (!name.contains(cheatSearch, Qt::CaseInsensitive)) continue;
        auto now = option.values.front();
        for (const auto& value : fbneoValues) if (value.key == option.key && std::ranges::count(option.values, value.value) > 0) now = value.value;
        const auto set = [this, key = option.key](const std::string& value) {
            const auto known = std::ranges::find_if(fbneoValues, [&](const auto& each) { return each.key == key; });
            if (known != fbneoValues.end()) known->value = value;
            else fbneoValues.push_back({key, value});
            window.player->setOption("FBNEO", {key, value});
        };
        if (option.values.size() == 2) {
            page.rows.push_back(toggle(Surface::Menu, name, now == option.values[1], [set, values = option.values](bool isOn) { set(values[isOn ? 1 : 0]); }));
            continue;
        }
        Choices choices;
        for (const auto& value : option.values) choices.emplace_back(QString::fromStdString(value), QString::fromStdString(fbneo::label(value)));
        page.rows.push_back(choice(Surface::Menu, name, choices, QString::fromStdString(now), [set](const QVariant& value) { set(value.toString().toStdString()); }));
    }
    return page;
}

} // namespace app
