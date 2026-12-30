// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QElapsedTimer>
#include <QMainWindow>
#include <QThreadPool>
#include <QTimer>
#include <QPointer>

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "bigpages.h"
#include "bindings.h"
#include "cheatstore.h"
#include "covers.h"
#include "detailspanel.h"
#include "drive.h"
#include "gamelist.h"
#include "gameview.h"
#include "keyboards.h"
#include "library.h"
#include "player.h"
#include "settings.h"
#include "settingdata.h"
#include "updates.h"
#include "veil.h"

class QActionGroup;
class QEventLoop;
class QKeyEvent;
class QLabel;
class QLineEdit;
class QListWidget;
class QSlider;
class QSplitter;
class QStackedWidget;
class QToolBar;

namespace app {

class ActivityView;
class SetupPage;

struct Options {
    std::string game;
    /** Empty: next to the program. */
    std::string dataFolder, coresFolder;
    /** For automatic tests: ends after this many frames, with no windows to click. */
    std::optional<unsigned> frames;
    /** The game doesn't start from its autosave. */
    bool fromStart = false;
    std::string screenshot;
    /** As if the computer had a touch screen: the mouse is the finger. */
    bool touch = false;
    /** Starts in the full-screen UI, whatever the settings say. */
    bool bigScreen = false;
    /** For tests: uses this games folder. */
    std::string library;
    /** Core options set over the app's. */
    std::vector<lemuroid::catalog::CoreVariable> coreOptions;
};

/** The app's window: the library, and the game when one is running. */
class MainWindow : public QMainWindow {
    Q_OBJECT
    /** Its pages do what the menus and dialogs of this window do. */
    friend class BigScreen;

public:
    MainWindow(Options options, const DataFolder& data, const QString& programFolder);
    ~MainWindow() override;

    /** Shows it, for the first time. */
    void start();
    /** [path]: a copy, since the library may change while it waits. [fromStart]: not from its autosave. */
    /** [mayCloseOther]: the user has already agreed to close the one that is running. */
    void openGame(QString path, const lemuroid::catalog::GameSystem* system = nullptr, bool fromStart = false, bool mayCloseOther = false);

signals:
    /** What goes on, or empty; [all]: 0 when it isn't known how much it is. */
    void activityChanged(const QString& text, int done, int all);
    /** Something that is done, or that starts. */
    void mentioned(const QString& text);

protected:
    void closeEvent(QCloseEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void changeEvent(QEvent* event) override;
    bool event(QEvent* event) override;
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    void createMenus();
    void createToolbar();
    QWidget* createLibraryPage();
    void updateLibrary();
    void updateSidebar();
    void updateEmptyText();
    void updateActions();
    void rescan();
    QStringList folders() const;
    void openLastGame();
    void waitFor(const QString& text, const std::function<void()>& task);
    /** Of another emulator: from its folder, or a ZIP file. */
    void chooseSaves(bool zip);
    /** [then]: once it's done, before the news of it. */
    void importSaves(const QString& source, const std::function<void()>& then = {});
    void doImportSaves(const QString& source, const std::function<void()>& then);
    /** The library as it is once it isn't looking for games any more. */
    void waitForScan();
    void waitIn(QEventLoop& loop, const QString& text, bool counts = false);
    void showNeededBios(const std::vector<NeededBios>& needed);
    void withNeededBios(const std::function<void(const std::vector<NeededBios>&)>& then);
    void checkBios();
    /** First-launch setup, in the UI that is on. [again]: the user asked for it. */
    void showSetup(bool again);
    /** The library is back. */
    void closeSetup();
    /** The menus, the toolbar and the status bar. */
    void showBars(bool shown);
    /** For its last page: setupBios, on another thread. */
    void findSetupBios();
    void importCovers();
    void importCoversFrom(const QString& folder);
    void fillRecent();
    /** The full-screen UI instead of the menus, the library and the settings' window; a game goes on. */
    void setBigScreen(bool on);
    /** What a new dialog goes over: the open one, or this. */
    QWidget* frontWindow();
    /** What happened, in a window of the UI that is on. */
    void tell(const QString& text, bool problem = false);
    /** The same, for what doesn't have to be read. [forMs]: how long it stays in the status bar; 0: until there's something else. */
    void mention(const QString& text, int forMs = 0);
    void updateTheme();
    void updateCovers();
    void resetSettings();
    static QString resettingText();
    void keyOf(const QString& keyboardId, SDL_Scancode place, bool down);
    /** Closing the running game saves where it is. */
    bool keepsPlace() const;
    /** What happens to its progress then. */
    QString closingText() const;
    /** Whether the user lets the running game go. */
    bool mayClose();
    /** Answers whoever drags it, too. */
    bool takesDrop(QDropEvent& event) const;
    void openDropped(const QString& path);
    void checkForUpdates(bool asked);
    void downloadArtwork();
    void downloadCheats();
    void linkDrive();
    /** [system]: only its saves; null: all. [asked]: by the user, who is told if it fails. */
    void syncDrive(const lemuroid::catalog::GameSystem* system, bool asked);
    /** The same, and waits for it, unless the user doesn't. */
    void waitForDrive(const lemuroid::catalog::GameSystem* system, const QString& text);
    void addGamesFolder();
    void addFolder(const QString& folder);
    void chooseGame();
    enum class SettingsPage { First, Controls, Cores };
    void showSettings(SettingsPage page = SettingsPage::First);
    void showContextMenu(const QPoint& place);
    void showAbout();
    void showKeys();
    /** Of the running game, made the first time. */
    std::shared_ptr<CheatStore> cheatsOfGame();
    /** Those that are on, to the game. Returns how many. */
    size_t sendCheats(const CheatStore& store);
    void updateControls();

    void gameStarted(const QString& path, const QString& systemId, const QString& title, bool usesKeyboard, bool fastForwards);
    void gameStopped(qint64 seconds);
    const lemuroid::catalog::GameSystem* askSystem(const QString& fileName, const std::vector<const lemuroid::catalog::GameSystem*>& systems);

    /** True if the key was for the app or the game, and nothing else should see it. */
    bool gameKey(const QKeyEvent& event, bool down);
    bool shortcut(const QKeyEvent& event);
    /** The key for the full-screen UI, Alt+Enter, and Escape to leave it: in a game that one is for the menu. */
    bool fullscreenKey(const QKeyEvent& event);
    void run(Action action, bool down);
    void setPaused(bool pause);
    void updateBackground();
    void updateCursor();
    /** What the screen was last used with. */
    void setTouched(bool now);
    void editTouchControls();
    void setFilter(const QString& filter);
    QString currentFilter() const;
    /** The settings, to the player and the menus. */
    void updatePlay();
    /** The resolution for all systems changed: tells the game that is open, if it follows it. */
    void updateResolution();
    void showActivity();
    /** The places for states, with what they have. [toLoad]: with the autosaves. */
    std::vector<StateSlot> stateSlots(bool toLoad) const;
    void setSlot(int chosen);
    void setDisks(int current, int all);
    void setMuted(bool mute);
    void lockFastForward(bool lock);
    void nextFilter();
    void setFpsMode(int mode);
    /** Between the window and the full-screen UI, with a game or without: F11, Alt+Enter and the button. */
    void switchUi();
    /** The window itself: only for setBigScreen(). */
    void setFullscreen(bool full);
    /** Over a game in full screen: the keys of its menu and, [withUi], of the other UI. */
    void hintKeys(bool withUi);
    /** The page and the game of the library, for the full-screen UI and from it. */
    bigscreen::Where placeShown() const;
    void showPlace(const bigscreen::Where& place);
    /** False: it isn't on this page. */
    bool selectGame(const QString& path);
    void setCoverSize(int size);
    void changeCoverSize(int by);
    QString libraryPage() const;
    bool listView() const { return settings.listView(libraryPage()); }
    void setListView(bool on);
    void updateView();
    void updateDetails();

    Options options;
    const DataFolder& data;
    Settings settings;
    Library library;
    Covers covers;
    CheatDownloads cheatDownloads;
    Updates updates;
    Drive drive;
    /** The user asked for the sync that is running. */
    bool driveAsked = false;
    /** Something was played and isn't synced yet: this system, or null: several. */
    bool unsynced = false;
    const lemuroid::catalog::GameSystem* unsyncedSystem = nullptr;
    /** A window shows the sync, and nothing else can start. */
    bool waitingForDrive = false;
    /** The user asked for the check that is running. */
    bool updateAsked = false;

    QStackedWidget* pages = nullptr;
    /** Nothing: until the full-screen UI draws. The library is only for the window. */
    QWidget* blankPage = nullptr;
    /** Where the game is drawn, and the page with it: those of what draws it. */
    QWidget* gamePage = nullptr;
    GameView* view = nullptr;
    struct GameScreen {
        GameView* view = nullptr;
        QWidget* page = nullptr;
    };
    /** By what they're for; OpenGL has another without vertical sync. */
    std::map<std::pair<GraphicsApi, bool>, GameScreen> screens;
    /** Chooses one, made the first time. */
    void useScreen(GraphicsApi api, bool vsync = true);
    void connectView(GameView* made);
    /** See GetScreen. */
    Screen getScreen(GraphicsApi api, const WantedOpenGl& openGl);
    QListWidget* sidebar = nullptr;
    QSplitter* splitter = nullptr;
    QToolBar* toolbar = nullptr;
    /** Its buttons for the library, and for a game. */
    QList<QAction*> gameButtons;
    /** Of states, in the menu and the toolbar. */
    QList<QAction*> stateActions;
    /** For games with several. */
    QAction* discButton = nullptr;
    QAction* continueButton = nullptr;
    QAction* pauseButton = nullptr;
    QLabel* heading = nullptr;
    DetailsPanel* details = nullptr;
    QAction* detailsAction = nullptr;
    QAction* toolbarAction = nullptr;
    QSlider* sizeSlider = nullptr;
    /** The size, while it changes. */
    QLabel* sizeText = nullptr;
    QTimer sizeTextTimer;
    QLineEdit* search = nullptr;
    GameGrid* grid = nullptr;
    QLabel* empty = nullptr;
    QWidget* emptyPage = nullptr;
    QStackedWidget* gridOrEmpty = nullptr;
    GameModel* model = nullptr;
    GameFilter* filter = nullptr;
    GameDelegate* delegate = nullptr;

    QMenu* gameMenu = nullptr;
    QMenu* slotMenu = nullptr;
    /** Only for games with several. */
    QMenu* diskMenu = nullptr;
    QActionGroup* diskActions = nullptr;
    QAction* muteAction = nullptr;
    QAction* keysAction = nullptr;
    QAction* rescanAction = nullptr;
    QAction* pauseAction = nullptr;
    QAction* systemFilterAction = nullptr;
    QAction* fullscreenAction = nullptr;
    /** Full screen, or its UI in the library. */
    QAction* fullscreenButton = nullptr;
    QAction* fastForwardAction = nullptr;
    QAction* gridAction = nullptr;
    QAction* listAction = nullptr;
    QActionGroup* filterActions = nullptr;
    QActionGroup* qualityActions = nullptr;
    QActionGroup* fpsActions = nullptr;
    QMenu* speedMenu = nullptr;
    QActionGroup* speedActions = nullptr;
    QMenu* qualityMenu = nullptr;
    QMenu* filterMenu = nullptr;
    QMenu* recentMenu = nullptr;
    QAction* fastButton = nullptr;
    QAction* filterButton = nullptr;
    /** What the app is busy with, at the right of the status bar. */
    ActivityView* activity = nullptr;
    int gamesFound = 0, filesScanned = 0, filesToScan = 0, coversDone = 0, coversAll = 0, cheatsDone = 0, cheatsAll = 0, driveDone = 0, driveAll = 0, coversImported = 0, coversToImport = 0;
    /** While it runs. */
    std::unique_ptr<QThread> coversImport;
    std::atomic<bool> stopCoversImport {false};
    QActionGroup* slotActions = nullptr;
    /** Menu entries that show their key, with their text without it. */
    std::vector<std::pair<QAction*, Action>> keyedActions;
    QStringList keyedTexts;

    /** While a game opens. */
    LoadingVeil* loading = nullptr;
    /** Games asked for that haven't ended. */
    int launches = 0;
    /** The finger that the full-screen UI follows. */
    std::optional<int> uiFinger;
    /** Until it has been held for long enough to show the options. */
    QTimer uiHold;
    /** In the full-screen UI, hidden by keys and gamepads until the mouse moves. */
    bool cursorAway = false;
    /** Since the app started: a gamepad that's on by then opens the full-screen UI. */
    QElapsedTimer running;
    bool touched = false, hasTouch = false, touchShown = false;
    bool playing = false, keyboardGame = false, touchGame = false;
    bool paused = false, wasMaximized = false, behindDialog = false, seen = false, closing = false, anyFailed = false;
    /** Closing: the full-screen UI is asked to stop, and it has. */
    bool leaving = false, undrawn = false;
    /** Ours: on Windows Qt can lose track of it, and then neither its keys nor showNormal() leave it. */
    bool fullscreen = false;
    /** The full-screen UI came with the game, and goes with it ("Start games in full screen"). */
    bool untilGameEnds = false;
    /** Changed of UI while the game was starting: it stays in that one, whatever the settings say. */
    bool uiSwitched = false;
    /** Until the full-screen UI draws. */
    QElapsedTimer uiStarting;
    int slot = 0;
    /** Until the app closes. */
    bool muted = false;
    int disk = 0, disks = 0;
    bool fastForwardLocked = false, canFastForward = false;
    /** Its hold key went down with it already on: letting it go turns it off. */
    bool fastForwardEnds = false;
    /** The game's file, whether or not it's in the library. */
    QString playingFile;
    Bindings keyboard;
    std::vector<Controls::Gamepad> gamepads;
    /** The game that was asked for last. */
    QString openingPath;
    /** The library's game that is running. */
    QString playingPath;
    const lemuroid::catalog::GameSystem* playingSystem = nullptr;
    /** What the library or its file calls it. */
    QString playingTitle;
    /** Its window keeps it too: the game may end first. */
    std::shared_ptr<CheatStore> cheatStore;
    CheatList cheatsOn;
    QElapsedTimer closingFor;

    /** Over the library. Null: it isn't open, or it's the full-screen UI's. */
    SetupPage* setupPage = nullptr;
    /** Of the library as it is now, once they are known. */
    std::optional<std::vector<NeededBios>> setupBios;
    bool findingBios = false, setupAgain = false;
    /** Before the player, which calls it. */
    std::unique_ptr<BigScreen> bigScreen;
    /** The last shortcut was from the keyboard, not from a gamepad. */
    bool keysUsed = true;
    /** Last: it uses the view, and ends first. */
    std::unique_ptr<Player> player;
    Keyboards keyboards {this};
    /** Of the keyboards that have a player of their own, by id. */
    std::map<QString, int> keyboardPlayers;
    /** Last: it ends before anything it uses goes. */
    QThreadPool checks;
};

} // namespace app
