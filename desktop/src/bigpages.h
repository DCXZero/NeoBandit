// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QImage>
#include <QObject>
#include <QStringList>
#include <QSet>
#include <QThreadPool>
#include <QTimer>
#include <QVariant>

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "bigscreen/ui.h"
#include "bindings.h"
#include "catalog/catalog.h"
#include "cheatstore.h"
#include "settingdata.h"

class QKeyEvent;

namespace app {

class MainWindow;
struct Game;

/** A place for a save state, as its lists show it. */
struct StateSlot {
    /** Session's: from 0, or an autosave. */
    int slot = 0;
    QString name;
    /** When it was saved, or that it's empty. */
    QString when;
    /** Empty: there is none. */
    QString picture = {};
    bool used = false;
    /** The autosave isn't for the user to write. */
    bool choosable = true;
    /** The autosave's: those of the sessions before. */
    std::vector<StateSlot> earlier = {};
};

/**
 * What the full-screen UI shows and does: the library, the settings and the menu of the running game, as its pages.
 * That menu is also the one of the window's UI, with none of the rest.
 * The UI itself runs on the player's thread; this is on the window's, and does with it what its own menus would.
 */
class BigScreen : public QObject, public bigscreen::Host {
    Q_OBJECT

public:
    using Surface = bigscreen::Surface;
    using Page = bigscreen::Page;
    using Row = bigscreen::Row;

    explicit BigScreen(MainWindow& window);
    ~BigScreen() override;

    /** [place]: what the window's library shows, to go on from there; null: the start screen of the settings. */
    void start(const std::optional<bigscreen::Where>& place);
    /** [stay]: the window's library goes on from where this one was. */
    void stop(bool stay);
    /** Instead of the window's UI. */
    bool isOn() const { return whole; }
    /** What is asked or told goes in it: it's on, or its menu is over the game. */
    bool isOpen() const { return whole || menuOpen(); }
    /** The graphics in the settings, for the next time it's drawn with no game. */
    void sendGraphics();
    void updateLook();
    void updateViews();
    void updateLibrary();
    /** They are of another kind now. */
    void forgetCovers();
    /** What a page shows may have changed. */
    void refresh();

    /** The keyboard, the mouse and the fingers are for it: there's no game, or its menu is open. */
    bool takesInput() const;
    /** For something that has to end first, with a message about it. */
    bool isWaiting() const { return waiting != nullptr; }
    void key(const QKeyEvent& event);
    /** A gamepad's button, while one is waited for. */
    void gamepadPressed(int code);
    /** Keyboards::Keyboard::id. */
    void keyboardUsed(const QString& id);

    void gameStarted();
    /** [file]: its path, or empty. */
    void gameStopped(const QString& file);
    /** Of the running game, or away. */
    void showMenu();
    void closeMenu();
    // Pages of that menu, right away.
    void showStates(bool toLoad);
    void showCheats();
    void askToReset();
    void askToClose();
    /** Another game, in place of the one that is running. */
    void askToOpen(const QString& path);

    /** What the app is busy with; empty: nothing. */
    /** [all]: 0 when it isn't known how much it is. */
    void setActivity(const QString& text, int done, int all);
    /** The game at [path] opens once one is chosen. */
    void chooseSystem(const QString& path, const std::vector<const lemuroid::catalog::GameSystem*>& systems);

    void showSetup(bool again);
    bool inSetup() const { return setup.has_value(); }
    void toast(const QString& text);
    void tell(const QString& text);
    /** [warning]: under the text, in red. */
    void ask(const QString& title, const QString& text, const QString& does, std::function<void()> then, const QString& warning = {});
    /** Until endWait(). [button]: null: there's none. */
    void wait(const QString& text, const QString& button, std::function<void()> does, bool counts = false);
    void endWait();

    // The UI's (see Host): on its thread.
    void run(std::function<void()> what) override;
    void back(Surface surface) override;
    void openCategory(int category) override;
    void play(const std::string& path) override;
    void showOptions(const std::string& path) override;
    void changeFavorite(const std::string& path) override;
    void setView(bigscreen::Place place, bigscreen::View view) override;
    void chooseGames() override;
    void showExit() override;
    void askPicture(const std::string& name, unsigned width, unsigned height) override;

    using Choices = std::vector<std::pair<QVariant, QString>>;
    static Choices fastForwardSpeeds() { return {{2, "x2"}, {4, "x4"}, {6, "x6"}, {8, "x8"}}; }

private:
    struct Level {
        std::function<Page()> make;
        /** Null: to the page before. */
        std::function<void()> back = {};
        /** It goes when the game ends. */
        bool ofGame = false;
        /** Of wait(). */
        bool waits = false;
    };
    bool menuOpen() const { return !stacks[size_t(Surface::Menu)].empty() || !stacks[size_t(Surface::Popup)].empty(); }
    std::vector<Level>& levels(Surface surface) { return stacks[size_t(surface)]; }
    void prepare();
    /** With the menu's surface free, for a page of the running game. False: there's no game. */
    bool overGame();
    void open(Surface surface, std::function<Page()> make, std::function<void()> back = {});
    void show(Surface surface);
    void goBack(Surface surface);
    /** Back until there are only [left] pages. */
    void close(Surface surface, size_t left = 0);

    // Rows. Those with a choice show their page again once it's made.
    static Row heading(const QString& text);
    static Row note(const QString& text, bool warning = false);
    static Row caution(const QString& text);
    static Row action(const QString& text, std::function<void()> does, const QString& icon = {}, const QString& value = {});
    static Row link(const QString& text, std::function<void()> does, const QString& icon = {}, const QString& value = {});
    Row toggle(Surface on, const QString& text, bool now, std::function<void(bool)> set);
    Row slider(const QString& text, int now, std::function<void(int)> set);
    /** Grey while HD mode isn't [used]. */
    Row hdQuality(bool used);
    Row choice(Surface on, const QString& text, const Choices& all, const QVariant& now, std::function<void(const QVariant&)> set);

    // The settings, in the order of their categories.
    Page generalPage(Surface on);
    Page libraryPage(Surface on);
    Page videoPage(Surface on);
    Page gamesPage(Surface on);
    Page controlsPage(Surface on);
    Page drivePage(Surface on);
    Page advancedPage();
    Page helpPage(Surface on);
    Page aboutApp();
    Page categoryPage(int category, Surface on);
    /** Each with its own page. */
    Page systemsPage(const QString& title, Surface on, const std::function<Page(const lemuroid::catalog::GameSystem&, Surface)>& page);
    Page choicesPage(const QString& title, Surface on, const Choices& all, const std::function<QString(const QString&)>& now,
                     const std::function<void(const QString&, const QString&)>& set);
    Page systemFiltersPage(Surface on);
    Page systemArtworksPage(Surface on);
    Page corePage(const lemuroid::catalog::GameSystem& system, Surface on);
    Page biosPage(Surface on);
    Page statesSyncPage(Surface on);
    static void addText(Page& page, const QString& text);
    Page creditsPage();
    Page licensePage();
    Page othersLicensesPage();
    Page logPage();
    Page buttonsPage(const QString& gamepad, const QString& name, Surface on);
    void changeCore(const lemuroid::catalog::GameSystem& system, const CoreSetting& setting, const std::string& value);
    void addReset(Page& page, const QString& name, const QString& question, const std::function<void()>& does);
    void resetCore(const lemuroid::catalog::GameSystem& system);
    /** [gamepad]: its kind; empty: the keyboard. */
    /** [another]: next to the one it has. */
    void waitForButton(const QString& gamepad, Action action, const QString& name, bool another);
    void chooseButton(int code);
    void endListening();

    /** First-launch setup: a page over everything (bigsetup.cpp). */
    Page setupPage();
    void goToSetup(int step);
    /** [whole]: with its last page, not left from the first one. */
    void endSetup(bool whole);
    void goToStart();
    void checkBios(Surface on);
    void showNeededBios(Surface on, const std::vector<NeededBios>& needed);

    /** Among the kinds of browse(): a folder can be chosen too. */
    static constexpr const char* FOLDERS = "/";
    /** Folders to choose from, or with [kinds] ("png") files. */
    void browse(Surface surface, const QString& title, const QStringList& kinds, std::function<void(const QString&)> done);
    /** In the system's own window. */
    void browseOutside(Surface surface, const QString& title, const QStringList& kinds, const std::function<void(const QString&)>& done);
    /** In pages, for a gamepad. */
    void browseHere(Surface surface, const QString& title, const QStringList& kinds, std::function<void(const QString&)> done);
    void browseIn(const QString& folder, const std::shared_ptr<struct Browsing>& how);
    void createFolder(const QString& parent, const QString& name, const std::shared_ptr<struct Browsing>& how);

    // The game's menu.
    Page menuPage();
    Page statesPage(bool toLoad);
    Row stateRow(const StateSlot& state, bool toLoad);
    Page filterPage();
    Page discsPage();
    void openStates(bool toLoad);
    void openReset();
    void openClose();
    void openCheats();
    Page cheatsPage();
    Page cheatOptionsPage(const lemuroid::cheats::Cheat& cheat);
    Page selectCheatsPage();
    Page fbneoPage();
    Row cheatSearchRow();
    CheatList cheatsShown(bool own) const;
    void sendCheats();
    void changeCheats(CheatList list);
    /** Asks first. [then]: before they go. */
    void deleteCheats(const CheatList& chosen, const std::function<void()>& then = {});
    void importCheats(const QString& path);
    void exportCheats(const QString& folder);
    void editCheat(const std::optional<lemuroid::cheats::Cheat>& cheat);

    Page optionsPage(const QString& path);
    void findPicture(const QString& name, unsigned width, unsigned height);
    void give(const QString& name, unsigned width, unsigned height, bigscreen::Pixels pixels);
    void findLetters();

    MainWindow& window;
    /** The UI is there; and it's more than the game's menu. */
    bool on = false, whole = false;
    std::array<std::vector<Level>, 3> stacks;
    struct Setup {
        int step;
        /** From the settings, not the first time. */
        bool again;
    };
    std::optional<Setup> setup;
    int category = 0;
    /** Asked to the drivers once. */
    QStringList cards;
    bool cardsKnown = false;
    struct Listening {
        QString gamepad;
        Action action;
        QString name;
        bool another;
    };
    std::optional<Listening> listening;
    /** What the button of wait() does, until it's over. */
    std::shared_ptr<std::function<void()>> waiting;
    QTimer listeningEnds, pictures;
    /** The running game's; it may end while they are downloaded. */
    std::shared_ptr<CheatStore> cheats;
    QString cheatsNews, cheatSearch;
    CheatList cheatsSelected;
    bool cheatsReady = false;
    std::vector<lemuroid::cheats::fbneo::Variable> fbneoCheats;
    std::vector<lemuroid::catalog::CoreVariable> fbneoValues;
    QString activity;
    int activityDone = 0, activityAll = 0;
    /** Whose names the buttons have in their page; null: any console's. */
    const lemuroid::catalog::GameSystem* namesOn = nullptr;
    /** QFontDatabase::WritingSystem: the ones looked for already. */
    QSet<int> lettersFound;
    QThreadPool pool;
};

} // namespace app
