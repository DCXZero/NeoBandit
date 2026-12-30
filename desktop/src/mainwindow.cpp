// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "mainwindow.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QEventLoop>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QImageReader>
#include <QInputDevice>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QOpenGLContext>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>
#include <QScreen>
#include <QSlider>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTextBrowser>
#include <QStyleHints>
#include <QStyleOptionSlider>
#include <QTimer>
#include <QToolBar>
#include <QHeaderView>
#include <QTreeWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cstdlib>

#include "aboutdialog.h"
#include "card.h"
#include "controlspage.h"
#include "coversimport.h"
#include "droplabel.h"
#include "keys.h"
#include "loadingbar.h"
#include "messages.h"
#include "playerspage.h"
#include "platform_sdl.h"
#include "saves/saves.h"
#include "savesimport.h"
#include "settingsdialog.h"
#include "setup.h"
#include "texts.h"
#include "theme.h"
#include "touchdialog.h"
#include "util/files.h"
#include "translate.h"

namespace catalog = lemuroid::catalog;

namespace app {

namespace {

constexpr const char* NAME = "NeoBandit";
constexpr const char* RESETTING = later("Restarts game.\nUnsaved progress will be lost.");
/** The app is still starting, in milliseconds: a gamepad that comes by then was there before. */
constexpr int STARTING = 2500;
/** For how long it says that something was started, in milliseconds: its progress is shown too. */
constexpr int STARTED = 4000;

constexpr int KIND_ROLE = Qt::UserRole, GROUP_ROLE = Qt::UserRole + 1;

/** The driver gives its newest version compatible with the one asked for; some only give the newest
 *  features when asked, so from the top. */
QOpenGLContext* createContext(QWindow* window, bool coreProfile, std::pair<int, int> atLeast) {
    for (const auto& [major, minor] : {std::pair{4, 6}, {4, 5}, {4, 3}, {3, 3}, {3, 0}}) {
        if (std::pair(major, minor) < atLeast) break;
        auto context = std::make_unique<QOpenGLContext>();
        auto format = window->requestedFormat();
        format.setVersion(major, minor);
        if (coreProfile) format.setProfile(QSurfaceFormat::CoreProfile);
        context->setFormat(format);
        if (context->create() && context->format().version() >= atLeast) return context.release();
    }
    return nullptr;
}

} // namespace

MainWindow::MainWindow(Options given, const DataFolder& data, const QString& programFolder)
        : options(std::move(given)), data(data), settings(QString::fromStdString(data.settingsFile())),
          library(QString::fromStdString(data.libraryFile()), QString::fromStdString(data.playedFile()), programFolder + "/data/libretro-db.sqlite",
                  QString::fromStdString(data.bios())),
          covers(QString::fromStdString(data.covers()), QString::fromStdString(data.ownCovers()), programFolder + "/data/covers.txt"),
          cheatDownloads(data), drive(data, QString::fromStdString(data.driveFile()), DriveService::ours()) {
    data.createRoms();
    setWindowTitle(NAME);
    setAcceptDrops(true);
    // Right-clicking the toolbar would hide it: View does.
    setContextMenuPolicy(Qt::NoContextMenu);
    applyTheme(settings.look());
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] { applyTheme(settings.look()); }, Qt::QueuedConnection);
    if (!options.library.empty()) settings.setGameFolders({QDir::fromNativeSeparators(QString::fromStdString(options.library))});

    pages = new QStackedWidget;
    gridAction = new QAction(icon("covers"), tl("&Grid of covers"), this);
    listAction = new QAction(icon("list"), tl("&List"), this);
    detailsAction = new QAction(tl("&Details next to the list"), this);
    detailsAction->setCheckable(true);
    detailsAction->setChecked(settings.details());
    connect(detailsAction, &QAction::toggled, this, [this](bool on) { settings.setDetails(on); updateView(); });
    pages->addWidget(createLibraryPage());
    blankPage = new QWidget;
    pages->addWidget(blankPage);
    setCentralWidget(pages);
    createMenus();
    createToolbar();
    statusBar()->setSizeGripEnabled(false);
    activity = new ActivityView;
    statusBar()->addPermanentWidget(activity);
    // The games don't move when it comes.
    statusBar()->setMinimumHeight(activity->sizeHint().height() + 6);
    loading = new LoadingVeil(this);

    bigScreen = std::make_unique<BigScreen>(*this);
    running.start();
    const std::string cores = options.coresFolder.empty() ? (programFolder + "/cores").toStdString() : options.coresFolder;
    player = std::make_unique<Player>(data, cores, [this](const std::string& name, const std::vector<const catalog::GameSystem*>& systems) {
        // On the player's thread, which waits for the answer.
        const catalog::GameSystem* chosen = nullptr;
        QMetaObject::invokeMethod(this, [&] { chosen = askSystem(QString::fromStdString(name), systems); }, Qt::BlockingQueuedConnection);
        return chosen;
    }, [this](GraphicsApi api, const WantedOpenGl& openGl) {
        Screen screen;
        QMetaObject::invokeMethod(this, [&] { screen = getScreen(api, openGl); }, Qt::BlockingQueuedConnection);
        return screen;
    });
    useScreen(GraphicsApi::OpenGL);
    connect(player.get(), &Player::started, this, &MainWindow::gameStarted);
    connect(player.get(), &Player::stopped, this, &MainWindow::gameStopped);
    connect(player.get(), &Player::failed, this, [this](const QString& message) {
        anyFailed = true;
        loading->end();
        if (!options.frames && !closing) tell(message, true);
    });
    connect(player.get(), &Player::gamepadsChanged, this, [this](const std::vector<Controls::Gamepad>& now) {
        gamepads = now;
        bigScreen->refresh();
        if (!now.empty() && settings.startBigScreen() == 1 && !options.frames && launches == 0 && options.game.empty() && !settings.openLastGame() && isActiveWindow() &&
            QApplication::activeModalWidget() == nullptr && !running.hasExpired(STARTING)) setBigScreen(true);
    });
    connect(player.get(), &Player::gamepadPressed, bigScreen.get(), &BigScreen::gamepadPressed);
    connect(player.get(), &Player::bigScreenWanted, this, [this] { if (launches == 0 && QApplication::activeModalWidget() == nullptr) setBigScreen(true); });
    connect(player.get(), &Player::bigScreenUsed, this, [this] {
        cursorAway = true;
        updateCursor();
    });
    connect(player.get(), &Player::bigScreenReady, this, [this](bool works) {
        if (!bigScreen->isOn()) return;
        loading->end();
        if (works) {
            if (uiStarting.isValid()) logLine("The full-screen UI was ready after " + std::to_string(uiStarting.elapsed()) + " ms");
            uiStarting.invalidate();
            pages->setCurrentWidget(gamePage);
            gamePage->setFocus();
            view->requestActivate();
            return updateCursor();
        }
        setBigScreen(false);
        if (options.frames) QCoreApplication::exit(1);
        else warn(this, tl("The full screen UI can't be drawn on this computer. The log says why."));
    });
    connect(player.get(), &Player::bigScreenStopped, this, [this] { if (leaving && !std::exchange(undrawn, true)) close(); });
    connect(player.get(), &Player::disksChanged, this, &MainWindow::setDisks);
    connect(player.get(), &Player::shortcut, this, [this](Action action, bool down) {
        // A dialog or a menu is in front.
        if (playing && ((!behindDialog && QApplication::activePopupWidget() == nullptr) || !down)) {
            keysUsed = false;
            run(action, down);
        }
    });
    connect(player.get(), &Player::touchControlsShown, this, [this](bool shown) {
        touchShown = shown;
        updateCursor();
    });
    hasTouch = touched = options.touch;
    for (const auto* device : QInputDevice::devices()) hasTouch |= device->type() == QInputDevice::DeviceType::TouchScreen;
    connect(&keyboards, &Keyboards::key, this, &MainWindow::keyOf);
    connect(&keyboards, &Keyboards::key, bigScreen.get(), [this](const QString& id, SDL_Scancode, bool down) { if (down) bigScreen->keyboardUsed(id); });
    updateControls();
    updatePlay();
    connect(player.get(), &Player::turboChanged, this, [this](const QString& path, const QString& buttons) {
        settings.setTurbo(QFileInfo(path).fileName(), buttons);
    });
    if (options.frames) player->stopAfter(*options.frames, options.screenshot);

    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        updateBackground();
        // Its colour may have been changed in the system's settings.
        if (state == Qt::ApplicationActive && accentChanged()) {
            updateTheme();
        }
    });
    // The computer is turning off, or the user signs out: the last chance to save.
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] { if (launches > 0) player->closeNow(4000); });
    qApp->installEventFilter(this);

    connect(&library, &Library::changed, this, &MainWindow::updateLibrary);
    uiHold.setSingleShot(true);
    connect(&uiHold, &QTimer::timeout, this, [this] { if (bigScreen->takesInput()) player->withBigScreen([](bigscreen::Ui& ui) { ui.hold(); }); });
    connect(&library, &Library::changed, bigScreen.get(), &BigScreen::updateLibrary);
    connect(&library, &Library::favoriteChanged, bigScreen.get(), &BigScreen::updateLibrary);
    connect(&library, &Library::favoriteChanged, this, [this](int row) {
        // Nothing else moves: the list stays where it is.
        model->refresh(row);
        const auto& games = library.games();
        const auto favorites = std::count_if(games.begin(), games.end(), [](const Game& game) { return game.favorite; });
        for (int i = 0; i < sidebar->count(); i++) {
            auto* item = sidebar->item(i);
            if (GameFilter::Kind(item->data(KIND_ROLE).toInt()) == GameFilter::Kind::Favorites) item->setData(SidebarDelegate::CountRole, QString::number(favorites));
        }
        updateEmptyText();
    });
    connect(&library, &Library::scanProgress, this, [this](int found, int done, int all) {
        gamesFound = found;
        filesScanned = done;
        filesToScan = all;
        showActivity();
    });
    connect(&library, &Library::scanFinished, this, [this](const QString& problem) {
        const auto count = library.games().size();
        showActivity();
        const auto result = problem.isEmpty() ? count == 1 ? tl("1 game") : tl("%1 games").arg(count) : tl("This folder can't be read: %1").arg(QDir::toNativeSeparators(problem));
        statusBar()->showMessage(result);
        emit mentioned(result);
        updateEmptyText();
        setupBios.reset();
        if (setupPage != nullptr) findSetupBios();
        // Also when nothing changed: it isn't looking any more.
        if (count == 0) bigScreen->updateLibrary();
        // Its list of BIOS files.
        bigScreen->refresh();
        if (!problem.isEmpty()) bigScreen->toast(result);
    });
    connect(&covers, &Covers::progress, this, [this](int done, int all) {
        coversDone = done;
        coversAll = all;
        showActivity();
        // Their places in the grid say it too.
        grid->viewport()->update();
    });
    connect(&covers, &Covers::ready, grid->viewport(), qOverload<>(&QWidget::update));
    connect(&covers, &Covers::ready, this, &MainWindow::updateDetails);
    covers.setDownloads(settings.downloadCovers());
    covers.setArtwork(settings.artwork(), settings.systemArtworks());
    connect(&cheatDownloads, &CheatDownloads::progress, this, [this](int done, int all) {
        cheatsDone = done;
        cheatsAll = all;
        showActivity();
    });
    connect(&cheatDownloads, &CheatDownloads::finished, this, [this](bool failed) {
        mention(failed ? tl("The cheats couldn't be downloaded. Is there a connection?") : tl("The cheats are downloaded"));
    });
    connect(&drive, &Drive::progress, this, [this](int done, int all) {
        driveDone = done;
        driveAll = all;
        showActivity();
    });
    connect(&drive, &Drive::finished, this, [this](const DriveResult& result) {
        showActivity();
        const bool asked = std::exchange(driveAsked, false);
        // Also when it fails: the next one tries again.
        if (!result.stopped) unsynced = false;
        const auto text = !result.problem.isEmpty() ? tl("Google Drive couldn't be synced: %1").arg(result.problem) :
                          result.failed > 0 ? tl("Google Drive: %1 files couldn't be synced. The log says why.").arg(result.failed) :
                          tl("Google Drive: %1 sent, %2 received").arg(result.uploaded).arg(result.downloaded);
        if (asked && !closing && (!result.problem.isEmpty() || result.failed > 0)) {
            tell(text, true);
        } else if (asked || !result.problem.isEmpty() || result.failed + result.uploaded + result.downloaded > 0) {
            mention(text);
        }
    });
    connect(&drive, &Drive::linkEnded, this, [this](const QString& problem) {
        // The browser is in front.
        auto* front = frontWindow();
        front->raise();
        front->activateWindow();
        if (problem.isEmpty()) syncDrive(nullptr, true);
        else tell(tl("Google Drive couldn't be linked:") + '\n' + problem, true);
    });
    connect(&updates, &Updates::checked, this, [this](const QString& version, const QString& page) {
        settings.setLastUpdateCheck(QDateTime::currentDateTime());
        const bool asked = std::exchange(updateAsked, false);
        showActivity();
        auto* parent = frontWindow();
        if (version.isEmpty()) {
            if (asked) tell(tl("This is the latest version."));
        } else if (bigScreen->isOpen()) {
            if (asked || launches == 0) bigScreen->ask(tl("NeoBandit %1 is available").arg(version), tl("Open its page to download it? It opens your browser."), tl("Open its page"),
                                                             [page] { QDesktopServices::openUrl(QUrl(page)); });
        } else if ((asked || (launches == 0 && setupPage == nullptr && QApplication::activeModalWidget() == nullptr)) &&
                   QMessageBox::question(parent, NAME, tl("NeoBandit %1 is available").arg(version) + ". " + tl("Open its page to download it?")) == QMessageBox::Yes) {
            QDesktopServices::openUrl(QUrl(page));
        }
    });
    connect(&updates, &Updates::failed, this, [this](const QString& problem) {
        logLine("Updates: " + problem.toStdString());
        const bool asked = std::exchange(updateAsked, false);
        showActivity();
        if (asked) tell(tl("Updates couldn't be checked:") + '\n' + problem, true);
    });

    if (!restoreGeometry(settings.windowGeometry())) {
        const auto room = screen()->availableSize();
        resize(std::min(1280, room.width()), std::min(740, room.height() - 40));
    }
    if (isFullScreen()) showNormal();
    if (!splitter->restoreState(settings.splitter())) {
        // In the list, room for the whole name of 19 in 20 of the best known games, or 7 in 10 next to when it was played. The rest is for the cover.
        const int side = sidebar->minimumWidth(), list = 640;
        splitter->setSizes({side, list, std::max(details->minimumWidth(), width() - side - list - 2 * splitter->handleWidth())});
    }
    updateLibrary();
    sidebar->setCurrentRow(settings.startScreen());
    updateActions();
    rescan();
    if (!options.frames && options.game.empty() && settings.openLastGame()) QTimer::singleShot(0, this, &MainWindow::openLastGame);
    // After those of the graphics and before the news of an update.
    if (!options.frames && options.game.empty() && !settings.setupDone()) QTimer::singleShot(700, this, [this] { if (launches == 0) showSetup(false); });
    // Once the window is there.
    if (!options.frames) QTimer::singleShot(500, this, [this] { if (launches == 0 && !bigScreen->isOn()) player->wakeGraphics(settings.graphicsApi(), settings.graphicsCard().toStdString()); });
    // A game that is about to open syncs what it needs.
    if (!options.frames && settings.autoSync()) QTimer::singleShot(1000, this, [this] { if (launches == 0) syncDrive(nullptr, false); });
    const auto last = settings.lastUpdateCheck();
    if (!options.frames && settings.updateDays() > 0 && (!last.isValid() || last.daysTo(QDateTime::currentDateTime()) >= settings.updateDays())) {
        QTimer::singleShot(3000, this, [this] { checkForUpdates(false); });
    }
}

MainWindow::~MainWindow() {
    qApp->removeEventFilter(this);
    for (const auto& [_, screen] : screens) screen.view->disconnect(this);
    // Saves the game, while the window it draws in is still there.
    player.reset();
    if (!coversImport) return;
    coversImport->disconnect(this);
    stopCoversImport = true;
    coversImport->wait();
}

// The window

void MainWindow::createMenus() {
    // Keys during a game are answered in shortcut(): menus only show them (see updateControls).
    const auto keyed = [this](QAction* action, Action does) {
        keyedActions.emplace_back(action, does);
        keyedTexts << action->text();
        return action;
    };
    auto* file = menuBar()->addMenu(tl("&File"));
    file->addAction(tl("&Open game..."), QKeySequence::Open, this, &MainWindow::chooseGame);
    recentMenu = file->addMenu(tl("&Recent games"));
    connect(recentMenu, &QMenu::aboutToShow, this, &MainWindow::fillRecent);
    file->addSeparator();
    file->addAction(tl("&Add games folder..."), this, &MainWindow::addGamesFolder);
    rescanAction = file->addAction(tl("Re&scan library"), QKeySequence(Qt::Key_F5), this, [this] { rescan(); });
    auto* importMenu = file->addMenu(tl("&Import"));
    importMenu->addAction(tl("Saves from a &folder..."), this, [this] { chooseSaves(false); });
    importMenu->addAction(tl("Saves from a &ZIP file..."), this, [this] { chooseSaves(true); });
    importMenu->addAction(tl("&RetroArch artwork..."), this, &MainWindow::importCovers);
    file->addSeparator();
    file->addAction(tl("Open the &NeoBandit folder"), this, [this] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdString(data.root())));
    });
    file->addSeparator();
    file->addAction(tl("E&xit"), this, &QWidget::close);

    gameMenu = menuBar()->addMenu(tl("&Game"));
    keyed(gameMenu->addAction(tl("Game &menu"), this, [this] { bigScreen->showMenu(); }), Action::Menu);
    pauseAction = keyed(gameMenu->addAction(tl("&Pause"), this, [this] { setPaused(!paused); }), Action::Pause);
    pauseAction->setCheckable(true);
    gameMenu->addAction(tl("&Restart..."), this, [this] { bigScreen->askToReset(); });
    gameMenu->addAction(tl("&Close game..."), QKeySequence("Ctrl+W"), this, [this] { bigScreen->askToClose(); });
    gameMenu->addSeparator();
    stateActions << gameMenu->addAction(tl("&Save state..."), this, [this] { bigScreen->showStates(false); })
                 << gameMenu->addAction(tl("&Load state..."), this, [this] { bigScreen->showStates(true); });
    slotMenu = gameMenu->addMenu("");
    stateActions << slotMenu->menuAction();
    slotActions = new QActionGroup(this);
    for (int i = 0; i < lemuroid::saves::MAX_STATES; i++) {
        auto* action = slotMenu->addAction(tl("State %1").arg(i + 1), this, [this, i] { slot = i; });
        action->setCheckable(true);
        action->setChecked(i == 0);
        slotActions->addAction(action);
    }
    gameMenu->addSeparator();
    diskMenu = gameMenu->addMenu(tl("&Disc"));
    diskActions = new QActionGroup(this);
    setDisks(0, 0);
    keyed(gameMenu->addAction(tl("C&heats..."), this, [this] { bigScreen->showCheats(); }), Action::Cheats);
    fastForwardAction = keyed(gameMenu->addAction(tl("&Fast-forward"), this, &MainWindow::lockFastForward), Action::FastForwardToggle);
    fastForwardAction->setCheckable(true);
    speedMenu = gameMenu->addMenu(tl("Fast-forward speed"));
    speedActions = new QActionGroup(this);
    for (const auto& [speed, name] : BigScreen::fastForwardSpeeds()) {
        auto* action = speedMenu->addAction(name, this, [this, speed = speed.toInt()] { settings.setFastForwardSpeed(speed); updatePlay(); });
        action->setCheckable(true);
        action->setData(speed);
        speedActions->addAction(action);
    }
    keyed(gameMenu->addAction(tl("Save a scree&nshot"), this, [this] { player->saveScreenshot(); }), Action::Screenshot);
    gameMenu->addSeparator();
    muteAction = keyed(gameMenu->addAction(tl("M&ute"), this, &MainWindow::setMuted), Action::Mute);
    muteAction->setCheckable(true);

    auto* viewMenu = menuBar()->addMenu(tl("&View"));
    filterMenu = viewMenu->addMenu(tl("&Video filter"));
    filterActions = new QActionGroup(this);
    for (const auto& [id, name] : videoFilters()) {
        auto* action = filterMenu->addAction(name, this, [this, id = id] { setFilter(id); });
        action->setCheckable(true);
        action->setData(id);
        filterActions->addAction(action);
    }
    filterMenu->addSeparator();
    qualityMenu = filterMenu->addMenu(tl("&HD mode quality"));
    qualityActions = new QActionGroup(this);
    for (int i = 0; i < int(hdQualities().size()); i++) {
        auto* action = qualityMenu->addAction(hdQualities()[i], this, [this, i] { settings.setHdQuality(i); updatePlay(); });
        action->setCheckable(true);
        qualityActions->addAction(action);
    }
    // Its text and whether it's there: see updatePlay().
    systemFilterAction = filterMenu->addAction("", this, [this](bool on) {
        const auto system = QString::fromStdString(playingSystem->dbName);
        // From the general one, or back to it.
        settings.setSystemFilter(system, on ? settings.filter() : QString());
        updatePlay();
    });
    systemFilterAction->setCheckable(true);
    auto* fpsMenu = viewMenu->addMenu(tl("Show &FPS"));
    fpsActions = new QActionGroup(this);
    for (int i = 0; i < int(fpsModes().size()); i++) {
        auto* action = fpsMenu->addAction(fpsModes()[i], this, [this, i] { setFpsMode(i); });
        action->setCheckable(true);
        fpsActions->addAction(action);
    }
    fpsMenu->addSeparator();
    keyed(fpsMenu->addAction(tl("&Next"), this, [this] { setFpsMode((settings.fpsMode() + 1) % int(fpsModes().size())); }), Action::ShowFps);
    viewMenu->addSeparator();
    auto* views = new QActionGroup(this);
    for (auto* action : {gridAction, listAction}) {
        action->setCheckable(true);
        // Its place there tells which one is on.
        action->setIconVisibleInMenu(false);
        views->addAction(action);
        viewMenu->addAction(action);
        connect(action, &QAction::triggered, this, [this, action] { setListView(action == listAction); });
    }
    viewMenu->addAction(detailsAction);
    viewMenu->addAction(tl("&Bigger covers"), QKeySequence("Ctrl++"), this, [this] { changeCoverSize(20); });
    viewMenu->addAction(tl("S&maller covers"), QKeySequence("Ctrl+-"), this, [this] { changeCoverSize(-20); });
    viewMenu->addSeparator();
    toolbarAction = viewMenu->addAction(tl("&Toolbar"), this, [this](bool on) {
        settings.setToolbar(on);
        toolbar->setVisible(on && !fullscreen);
    });
    toolbarAction->setCheckable(true);
    toolbarAction->setChecked(settings.toolbar());
    fullscreenAction = keyed(viewMenu->addAction(tl("Full screen U&I"), this, &MainWindow::switchUi), Action::FullScreen);
    fullscreenAction->setCheckable(true);

    auto* tools = menuBar()->addMenu(tl("&Tools"));
    tools->addAction(tl("&Settings..."), QKeySequence("Ctrl+,"), this, [this] { showSettings(); });
    tools->addAction(tl("&Controls..."), this, [this] { showSettings(SettingsPage::Controls); });
    tools->addSeparator();
    tools->addAction(tl("Download all &artwork"), this, &MainWindow::downloadArtwork);
    tools->addAction(tl("Download all c&heats"), this, &MainWindow::downloadCheats);
    tools->addAction(text("bios_check_title"), this, &MainWindow::checkBios);

    auto* help = menuBar()->addMenu(tl("&Help"));
    keysAction = help->addAction(tl("&Keys"), QKeySequence(Qt::Key_F1), this, &MainWindow::showKeys);
    help->addAction("&Wiki", this, [] { QDesktopServices::openUrl(QUrl(WIKI)); });
    help->addAction(text("about_report_problem"), this, [] { QDesktopServices::openUrl(QUrl(PROBLEMS_PAGE)); });
    help->addAction(tl("Copy version info"), this, [this] {
        QGuiApplication::clipboard()->setText(versionReport());
        mention(tl("Copied"));
    });
    help->addSeparator();
    help->addAction(tl("Emulated &systems"), this, [this] { showSystems(this, data); });
    help->addAction(tl("Check for &updates"), this, [this] { checkForUpdates(true); });
    help->addAction(tl("Show the &log"), this, [this] { showInFolder(QString::fromStdString(data.logFile())); });
    help->addSeparator();
    help->addAction(tl("&About"), this, &MainWindow::showAbout);
    // As the toolbar's buttons.
    for (auto* menu : {file, gameMenu, viewMenu, tools, help}) connect(menu, &QMenu::aboutToShow, this, [this] { bigScreen->closeMenu(); });
    // With the menu bar hidden (full screen) their shortcuts still work.
    for (auto* menu : {file, gameMenu, viewMenu, tools}) for (auto* action : menu->actions()) if (!action->shortcut().isEmpty()) addAction(action);
}

/** The last ones that are still in the library. */
void MainWindow::fillRecent() {
    recentMenu->clear();
    std::vector<const Game*> played;
    for (const auto& game : library.games()) if (game.lastPlayed.isValid()) played.push_back(&game);
    constexpr size_t MOST = 10;
    const auto end = played.begin() + std::ptrdiff_t(std::min(MOST, played.size()));
    std::partial_sort(played.begin(), end, played.end(), [](const auto* one, const auto* other) { return one->lastPlayed > other->lastPlayed; });
    for (auto place = played.begin(); place != end; ++place) {
        const auto& game = **place;
        recentMenu->addAction(QIcon(":/systems/" + systemGroup(*game.system) + ".png"), QString(game.title).replace('&', "&&"), this,
                              [this, path = game.path, system = game.system] { openGame(path, system); });
    }
    if (played.empty()) recentMenu->addAction(tl("None yet"))->setEnabled(false);
}

/** What's used most, for the library or for the game that is running; the same for both at the other end. */
void MainWindow::createToolbar() {
    toolbar = addToolBar(tl("Toolbar"));
    toolbar->setMovable(false);
    toolbar->setIconSize({24, 24});
    toolbar->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    const auto button = [this](const char* picture, const QString& name, const QString& tip, auto does) {
        auto* action = toolbar->addAction(icon(picture), name, this, [this, does] {
            // They do what they say to the game, not under its menu.
            bigScreen->closeMenu();
            does();
        });
        action->setToolTip(tip);
        return action;
    };
    // Below its button.
    const auto popup = [this](QMenu* menu, QAction* from) {
        const auto* place = toolbar->widgetForAction(from);
        menu->popup(place->mapToGlobal(QPoint(0, place->height())));
    };
    // The library's, the game's in groups, the app's. They keep their places: those of no use now are grey.
    button("open", tl("Open"), tl("Play a game from anywhere"), [this] { chooseGame(); });
    continueButton = button("play", tl("Continue"), {}, [this] { openLastGame(); });
    toolbar->addSeparator();
    pauseButton = button("pause", tl("Pause"), tl("Pause"), [this] { setPaused(!paused); });
    gameButtons << pauseButton << button("reset", tl("Restart"), tl("Start the game again"), [this] { bigScreen->askToReset(); })
                << button("close", tl("Close"), tl("Close the game"), [this] { bigScreen->askToClose(); });
    toolbar->addSeparator();
    stateActions << button("save", tl("Save"), tl("Save state"), [this] { bigScreen->showStates(false); })
                 << button("load", tl("Load"), tl("Load state"), [this] { bigScreen->showStates(true); });
    discButton = button("disc", tl("Disc"), tl("Change the disc"), [this, popup] { popup(diskMenu, discButton); });
    discButton->setVisible(false);
    toolbar->addSeparator();
    fastButton = button("fast", tl("Fast"), tl("Fast-forward"), [this] { lockFastForward(!fastForwardLocked); });
    fastButton->setCheckable(true);
    gameButtons << button("cheats", tl("Cheats"), tl("Cheats"), [this] { bigScreen->showCheats(); });
    toolbar->addSeparator();
    filterButton = button("filter", tl("Filter"), tl("Video filter"), [this, popup] { popup(filterMenu, filterButton); });
    gameButtons << filterButton << button("camera", tl("Screenshot"), tl("Save a screenshot"), [this] { player->saveScreenshot(); });
    auto* space = new QWidget;
    space->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolbar->addWidget(space);
    button("controls", tl("Controls"), tl("Keys and gamepad buttons"), [this] { showSettings(SettingsPage::Controls); });
    button("settings", tl("Settings"), tl("Settings"), [this] { showSettings(); });
    fullscreenButton = button("fullscreen", tl("Full screen UI"), {}, [this] { switchUi(); });
    toolbar->setVisible(settings.toolbar());
}

QWidget* MainWindow::createLibraryPage() {
    sidebar = new QListWidget;
    sidebar->setItemDelegate(new SidebarDelegate(sidebar));
    sidebar->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    sidebar->setObjectName("sidebar");
    sidebar->setIconSize({22, 22});
    sidebar->setFrameShape(QFrame::NoFrame);
    // Any system's name fits, even when its first game comes later.
    QStringList names {tl("All games"), tl("Favorites"), tl("Recent"), tl("Most played"), tl("Discover")};
    for (const auto& maker : systemsByMaker()) for (const auto* system : maker.systems) names << groupName(systemGroup(*system));
    sidebar->ensurePolished();
    sidebar->setMinimumWidth(SidebarDelegate::widthFor(names, sidebar->fontMetrics(), 22) + sidebar->verticalScrollBar()->sizeHint().width());
    connect(sidebar, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        if (item == nullptr) return;
        filter->show(GameFilter::Kind(item->data(KIND_ROLE).toInt()), item->data(GROUP_ROLE).toString());
        updateView();
        grid->scrollToTop();
        updateEmptyText();
    });

    search = new QLineEdit;
    search->setPlaceholderText(tl("Search"));
    search->setClearButtonEnabled(true);
    search->addAction(icon("search"), QLineEdit::LeadingPosition);
    search->setMinimumWidth(110);
    search->setMaximumWidth(260);
    sizeSlider = new QSlider(Qt::Horizontal);
    sizeSlider->setFixedWidth(120);
    sizeSlider->setToolTip(tl("Size of the covers"));
    sizeText = new QLabel(this);
    sizeText->setObjectName("sizeText");
    sizeText->setAttribute(Qt::WA_TransparentForMouseEvents);
    sizeText->hide();
    sizeTextTimer.setSingleShot(true);
    sizeTextTimer.setInterval(1000);
    connect(&sizeTextTimer, &QTimer::timeout, this, [this] { sizeSlider->isSliderDown() ? sizeTextTimer.start() : sizeText->hide(); });
    connect(sizeSlider, &QSlider::valueChanged, this, &MainWindow::setCoverSize);
    heading = new QLabel;
    heading->setMinimumWidth(60);
    heading->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto* bar = new QHBoxLayout;
    bar->setContentsMargins(18, 5, 14, 4);
    bar->setSpacing(6);
    bar->addWidget(heading, 3);
    for (auto* action : {gridAction, listAction}) {
        auto* button = new QToolButton;
        button->setDefaultAction(action);
        button->setIconSize({20, 20});
        bar->addWidget(button);
    }
    bar->addSpacing(6);
    bar->addWidget(sizeSlider);
    bar->addSpacing(12);
    bar->addWidget(search, 2);

    model = new GameModel(library, this);
    filter = new GameFilter(this);
    filter->setSourceModel(model);
    delegate = new GameDelegate(covers, this);
    grid = new GameGrid(delegate);
    grid->setObjectName("games");
    grid->setUniformItemSizes(true);
    scrollByTouch(grid);
    grid->setLayoutMode(QListView::Batched);
    grid->setBatchSize(500);
    grid->setFrameShape(QFrame::NoFrame);
    grid->setMouseTracking(true);
    grid->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    grid->setContextMenuPolicy(Qt::CustomContextMenu);
    grid->setModel(filter);
    connect(grid, &QListView::activated, this, [this](const QModelIndex& index) {
        const auto& game = model->game(filter->mapToSource(index).row());
        openGame(game.path, game.system);
    });
    connect(grid, &QWidget::customContextMenuRequested, this, &MainWindow::showContextMenu);
    connect(grid, &GameGrid::starClicked, this, [this](const QModelIndex& index) {
        library.setFavorite(index.data(GameModel::PathRole).toString(), !index.data(GameModel::FavoriteRole).toBool());
    });
    connect(search, &QLineEdit::textChanged, this, [this](const QString& text) {
        filter->search(text);
        grid->scrollToTop();
        updateEmptyText();
    });
    connect(search, &QLineEdit::returnPressed, this, [this] {
        if (filter->rowCount() == 0) return;
        grid->setFocus();
        grid->setCurrentIndex(filter->index(0, 0));
    });

    empty = new QLabel;
    empty->setAlignment(Qt::AlignCenter);
    empty->setWordWrap(true);
    auto* add = new QPushButton(tl("Choose your games folder..."));
    add->setObjectName("addFolder");
    connect(add, &QPushButton::clicked, this, &MainWindow::addGamesFolder);
    emptyPage = new QWidget;
    auto* emptyLayout = new QVBoxLayout(emptyPage);
    emptyLayout->addStretch();
    emptyLayout->addWidget(empty);
    emptyLayout->addSpacing(12);
    emptyLayout->addWidget(add, 0, Qt::AlignCenter);
    emptyLayout->addStretch();
    gridOrEmpty = new QStackedWidget;
    gridOrEmpty->addWidget(grid);
    gridOrEmpty->addWidget(emptyPage);

    auto* right = new QWidget;
    right->setObjectName("library");
    right->setAttribute(Qt::WA_StyledBackground);
    auto* rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(0);
    rightLayout->addLayout(bar);
    rightLayout->addWidget(gridOrEmpty, 1);
    splitter = new QSplitter;
    splitter->setHandleWidth(1);
    splitter->addWidget(sidebar);
    splitter->addWidget(right);
    details = new DetailsPanel(covers);
    connect(details, &DetailsPanel::play, this, [this](const QString& path) {
        if (const auto* game = library.find(path)) openGame(path, game->system);
    });
    connect(details, &DetailsPanel::favorite, &library, &Library::setFavorite);
    connect(grid->selectionModel(), &QItemSelectionModel::currentChanged, this, &MainWindow::updateDetails);
    splitter->addWidget(details);
    splitter->setStretchFactor(1, 1);
    splitter->setStretchFactor(2, 1);
    for (int i = 0; i < splitter->count(); i++) splitter->setCollapsible(i, false);
    updateView();
    return splitter;
}

void MainWindow::updateLibrary() {
    const auto selected = grid->currentIndex().data(GameModel::PathRole).toString();
    const auto* scrollBar = grid->verticalScrollBar();
    const int scrolled = scrollBar->value();
    model->reload();
    updateSidebar();
    if (!selected.isEmpty()) selectGame(selected);
    // Laid out after this returns.
    QTimer::singleShot(0, grid, [this, scrolled] { grid->verticalScrollBar()->setValue(scrolled); });
    updateEmptyText();
    updateActions();
}

bool MainWindow::selectGame(const QString& path) {
    for (int row = 0; row < filter->rowCount(); row++) {
        const auto index = filter->index(row, 0);
        if (index.data(GameModel::PathRole).toString() != path) continue;
        grid->setCurrentIndex(index);
        return true;
    }
    return false;
}

bigscreen::Where MainWindow::placeShown() const {
    using bigscreen::Shelf;
    using Kind = GameFilter::Kind;
    bigscreen::Where place {bigscreen::Tab::Games, Shelf::None, {}, grid->currentIndex().data(GameModel::PathRole).toString().toStdString()};
    const auto* item = sidebar->currentItem();
    if (item == nullptr) return place;
    const auto on = [&place](Shelf shelf) {
        place.tab = bigscreen::Tab::Home;
        place.shelf = shelf;
    };
    switch (Kind(item->data(KIND_ROLE).toInt())) {
        case Kind::All: break;
        case Kind::Favorites: place.tab = bigscreen::Tab::Favorites; break;
        case Kind::Recent: on(Shelf::Recent); break;
        case Kind::MostPlayed: on(Shelf::MostPlayed); break;
        case Kind::Discover: on(Shelf::Discover); break;
        case Kind::Group:
            place.tab = bigscreen::Tab::Systems;
            place.system = item->data(GROUP_ROLE).toString().toStdString();
            break;
    }
    return place;
}

void MainWindow::showPlace(const bigscreen::Where& place) {
    using bigscreen::Shelf;
    using Kind = GameFilter::Kind;
    const auto group = QString::fromStdString(place.system), game = QString::fromStdString(place.game);
    // Nothing chosen there, such as in the settings: the page stays.
    if (group.isEmpty() && game.isEmpty()) return;
    const auto kind = !group.isEmpty() ? Kind::Group : place.tab == bigscreen::Tab::Favorites || place.shelf == Shelf::Favorites ? Kind::Favorites : place.shelf == Shelf::Recent ? Kind::Recent :
                      place.shelf == Shelf::MostPlayed ? Kind::MostPlayed : place.shelf == Shelf::Discover ? Kind::Discover : Kind::All;
    for (int i = 0; i < sidebar->count(); i++) {
        auto* item = sidebar->item(i);
        // The title of the systems has none.
        if (item->data(KIND_ROLE).isValid() && Kind(item->data(KIND_ROLE).toInt()) == kind && item->data(GROUP_ROLE).toString() == group) sidebar->setCurrentItem(item);
    }
    if (game.isEmpty() || selectGame(game)) return;
    // What was being searched for here hides it.
    search->clear();
    selectGame(game);
}

void MainWindow::updateSidebar() {
    int favorites = 0, recent = 0, played = 0;
    QHash<QString, int> counts;
    for (const auto& game : library.games()) {
        favorites += game.favorite;
        recent += isRecent(game);
        played += hasPlayTime(game);
        counts[systemGroup(*game.system)]++;
    }
    const auto discover = discoverGames(library.games(), QDate::currentDate());
    filter->setDiscover(discover);
    auto kind = GameFilter::Kind::All;
    QString group;
    if (const auto* item = sidebar->currentItem()) {
        kind = GameFilter::Kind(item->data(KIND_ROLE).toInt());
        group = item->data(GROUP_ROLE).toString();
    }
    const QSignalBlocker quiet(sidebar);
    sidebar->clear();
    auto add = [&](const QString& name, GameFilter::Kind itemKind, const QString& iconName, const QString& itemGroup, int count) {
        auto* item = new QListWidgetItem(name, sidebar);
        item->setData(SidebarDelegate::CountRole, QString::number(count));
        item->setData(KIND_ROLE, int(itemKind));
        item->setData(GROUP_ROLE, itemGroup);
        if (!itemGroup.isEmpty()) item->setIcon(QIcon(":/systems/" + itemGroup + ".png"));
        else item->setIcon(icon(iconName));
        if (itemKind == kind && itemGroup == group) sidebar->setCurrentItem(item);
    };
    add(tl("All games"), GameFilter::Kind::All, "games", {}, int(library.games().size()));
    add(tl("Favorites"), GameFilter::Kind::Favorites, "favorite", {}, favorites);
    add(tl("Recent"), GameFilter::Kind::Recent, "recent", {}, recent);
    add(tl("Most played"), GameFilter::Kind::MostPlayed, "most", {}, played);
    add(tl("Discover"), GameFilter::Kind::Discover, "discover", {}, int(discover.size()));
    QStringList shown;
    for (const auto& maker : systemsByMaker()) for (const auto* system : maker.systems) {
        const auto itemGroup = systemGroup(*system);
        if (counts.value(itemGroup) == 0 || shown.contains(itemGroup)) continue;
        if (shown.isEmpty()) {
            // Only a title.
            auto* title = new QListWidgetItem(tl("Systems"), sidebar);
            title->setFlags(Qt::NoItemFlags);
        }
        shown << itemGroup;
        add(groupName(itemGroup), GameFilter::Kind::Group, {}, itemGroup, counts.value(itemGroup));
    }
    // The system's last game is gone.
    if (sidebar->currentItem() == nullptr) {
        sidebar->setCurrentRow(0);
        filter->show(GameFilter::Kind::All);
        updateView();
    }
}

void MainWindow::updateEmptyText() {
    const bool noFolders = settings.gameFolders().isEmpty();
    const bool noGames = library.games().empty();
    if (library.scanning() && noGames) empty->setText(tl("Looking for games..."));
    else if (noFolders && noGames) empty->setText("<h2>" + tl("Welcome to NeoBandit") + "</h2>" + tl("Choose the folder with your games, or put them in this one:") + "<br>" +
                                              QDir::toNativeSeparators(QString::fromStdString(data.roms())).toHtmlEscaped() + "<br><br>" + tl("Dropping a game here plays it."));
    else if (noGames) empty->setText(tl("No games were found in your folders."));
    else if (!search->text().isEmpty()) empty->setText(tl("Nothing matches \"%1\".").arg(search->text().toHtmlEscaped()));
    else empty->setText(tl("Nothing here yet."));
    emptyPage->findChild<QPushButton*>("addFolder")->setVisible(noGames && !library.scanning());
    const int shown = filter->rowCount();
    gridOrEmpty->setCurrentIndex(shown == 0 ? 1 : 0);
    updateDetails();
    if (const auto* item = sidebar->currentItem()) {
        heading->setText(QString("<span style='font-size:13pt; font-weight:600'>%1</span>&nbsp;&nbsp;<span style='color:%2'>%3</span>")
                .arg(item->text().toHtmlEscaped(), QApplication::palette().color(QPalette::PlaceholderText).name(), shown == 1 ? tl("1 game") : tl("%1 games").arg(shown)));
    }
}

void MainWindow::updateActions() {
    for (auto* action : gameMenu->actions()) action->setEnabled(playing);
    gameMenu->setEnabled(playing);
    pauseAction->setChecked(paused);
    fastForwardAction->setChecked(fastForwardLocked);
    if (!canFastForward) fastForwardAction->setEnabled(false);
    speedMenu->setEnabled(playing && canFastForward);
    muteAction->setChecked(muted);
    fastButton->setEnabled(playing && canFastForward);
    fastButton->setChecked(playing && fastForwardLocked);
    // In a game F1 is for the menu, and F5 for nothing. The full screen UI has its own.
    const bool inLibrary = !playing && !bigScreen->isOn();
    keysAction->setShortcut(inLibrary ? QKeySequence(Qt::Key_F1) : QKeySequence());
    rescanAction->setShortcut(inLibrary ? QKeySequence(Qt::Key_F5) : QKeySequence());
    fullscreenAction->setChecked(fullscreen);
    discButton->setVisible(playing && disks > 1);
    for (auto* button : gameButtons) button->setEnabled(playing);
    // Some cores have no states.
    const bool states = playing && playingSystem != nullptr && playingSystem->cores.front().statesSupported;
    for (auto* action : stateActions) action->setEnabled(states);
    pauseButton->setIcon(icon(paused ? "play" : "pause"));
    pauseButton->setIconText(paused ? tl("Resume") : tl("Pause"));
    pauseButton->setToolTip(paused ? tl("Resume") : tl("Pause"));
    const auto* last = library.lastPlayed();
    continueButton->setEnabled(last != nullptr && !playing);
    continueButton->setToolTip(last != nullptr ? tl("Play %1").arg(last->title) : tl("Play the last game again"));
}

/** The user's, and the app's own. */
QStringList MainWindow::folders() const {
    auto all = settings.gameFolders();
    const auto own = QString::fromStdString(data.roms());
    if (QFileInfo::exists(own) && !all.contains(own)) all << own;
    return all;
}

void MainWindow::rescan() {
    library.scan(folders());
    // There may be a connection now.
    covers.retry();
    updateEmptyText();
    // Also there: it's looking for them.
    if (library.games().empty()) bigScreen->updateLibrary();
}

void MainWindow::openLastGame() {
    const auto* game = library.lastPlayed();
    if (game != nullptr && launches == 0 && QFileInfo::exists(game->path)) openGame(game->path, game->system);
}

void MainWindow::checkForUpdates(bool asked) {
    updateAsked = updateAsked || asked;
    updates.check();
    showActivity();
}

void MainWindow::downloadArtwork() {
    mention(tl("Downloading artwork..."), STARTED);
    covers.downloadAll(library.games());
}

void MainWindow::downloadCheats() {
    mention(tl("Downloading cheats..."), STARTED);
    cheatDownloads.start(library.games());
}

/** Does it on another thread, with nothing else starting meanwhile. */
void MainWindow::waitFor(const QString& text, const std::function<void()>& task) {
    const std::unique_ptr<QThread> work(QThread::create(task));
    QEventLoop loop;
    connect(work.get(), &QThread::finished, &loop, &QEventLoop::quit);
    work->start();
    waitIn(loop, text);
    work->wait();
}

void MainWindow::waitForScan() {
    if (!library.scanning()) return;
    QEventLoop loop;
    connect(&library, &Library::scanFinished, &loop, &QEventLoop::quit);
    waitIn(loop, tl("Looking for games..."), true);
}

/** Until [loop] ends. [counts]: how much of it is done is that of showActivity(). */
void MainWindow::waitIn(QEventLoop& loop, const QString& text, bool counts) {
    auto* front = QApplication::activeWindow();
    WaitDialog waiting(text, QString(), front != nullptr ? front : this);
    waiting.setWindowTitle(NAME);
    waiting.setMinimumDuration(0);
    waiting.setWindowFlags(Qt::Dialog | Qt::CustomizeWindowHint | Qt::WindowTitleHint);
    // Over the window's UI, one that keeps the rest from being used meanwhile.
    if (!bigScreen->isOn()) waiting.show();
    else bigScreen->wait(text, QString(), {}, counts);
    if (counts) {
        connect(this, &MainWindow::activityChanged, &waiting, [&waiting](const QString&, int done, int all) { waiting.setDone(done, all); });
        waiting.setDone(activity->done(), activity->all());
    }
    loop.exec();
    bigScreen->endWait();
}

void MainWindow::withNeededBios(const std::function<void(const std::vector<NeededBios>&)>& then) {
    waitForScan();
    std::vector<NeededBios> needed;
    waitFor(text("bios_check_title"), [&, games = library.games()] { needed = neededBios(games, data); });
    then(needed);
}

void MainWindow::checkBios() {
    withNeededBios([this](const std::vector<NeededBios>& needed) { showNeededBios(needed); });
}

void MainWindow::showNeededBios(const std::vector<NeededBios>& needed) {
    if (needed.empty()) return tell(text("bios_check_fine"));
    QDialog dialog(frontWindow());
    dialog.setWindowTitle(text("bios_check_title"));
    auto* tree = new QTreeWidget;
    tree->setHeaderLabels({tl("File"), tl("System"), tl("Games")});
    tree->setRootIsDecorated(false);
    tree->setSelectionMode(QAbstractItemView::NoSelection);
    tree->setFocusPolicy(Qt::NoFocus);
    std::optional<bool> last;
    for (const auto& one : needed) {
        if (last != one.required) {
            auto* section = new QTreeWidgetItem(tree, {neededBiosTitle(one.required)});
            section->setFirstColumnSpanned(true);
            auto font = tree->font();
            font.setBold(true);
            section->setFont(0, font);
        }
        last = one.required;
        new QTreeWidgetItem(tree, {one.file, one.system, QString::number(one.games)});
    }
    tree->header()->setStretchLastSection(false);
    tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (const int column : {1, 2}) tree->header()->setSectionResizeMode(column, QHeaderView::ResizeToContents);
    auto* folder = new QPushButton(tl("Open the BIOS folder"));
    folder->setAutoDefault(false);
    connect(folder, &QPushButton::clicked, &dialog, [this] {
        const auto place = QString::fromStdString(data.bios());
        QDir().mkpath(place);
        QDesktopServices::openUrl(QUrl::fromLocalFile(place));
    });
    auto* closing = new QPushButton(tl("Close"));
    closing->setDefault(true);
    connect(closing, &QPushButton::clicked, &dialog, &QDialog::accept);
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(folder);
    buttons->addStretch();
    buttons->addWidget(closing);
    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(18, 18, 18, 14);
    layout->setSpacing(12);
    layout->addWidget(noteLabel(neededBiosPlace(needed)));
    layout->addWidget(tree, 1);
    layout->addLayout(buttons);
    dialog.resize(620, std::min(480, screen()->availableSize().height() - 80));
    dialog.exec();
}

void MainWindow::showSetup(bool again) {
    setupAgain = again;
    if (bigScreen->isOn()) return bigScreen->showSetup(again);
    // Something is being asked: the next time.
    if (setupPage != nullptr || playing || QApplication::activeModalWidget() != nullptr) return;
    setupPage = new SetupPage(settings, library, again);
    connect(setupPage, &SetupPage::themeChanged, this, &MainWindow::updateTheme);
    connect(setupPage, &SetupPage::filterChanged, this, &MainWindow::updatePlay);
    // It may have moved to the other UI meanwhile.
    const auto next = [this, asked = QPointer(setupPage)] { if (asked != nullptr && asked == setupPage) setupPage->next(); };
    connect(setupPage, &SetupPage::chooseGames, this, [this, next] {
        const auto folder = QFileDialog::getExistingDirectory(this, text("setup_games_title"));
        if (folder.isEmpty()) return;
        addFolder(folder);
        next();
    });
    connect(setupPage, &SetupPage::importSaves, this, [this, next](const QString& source) {
        const auto from = source.isEmpty() ? QFileDialog::getExistingDirectory(this, tl("Choose the other emulator's folder, or the one with its saves")) : source;
        if (!from.isEmpty()) importSaves(from, next);
    });
    connect(setupPage, &SetupPage::showBios, this, [this] { if (setupBios) showNeededBios(*setupBios); });
    connect(setupPage, &SetupPage::finished, this, [this] {
        settings.setSetupDone(true);
        closeSetup();
    });
    showBars(false);
    pages->addWidget(setupPage);
    pages->setCurrentWidget(setupPage);
    findSetupBios();
}

void MainWindow::closeSetup() {
    auto* page = std::exchange(setupPage, nullptr);
    pages->setCurrentIndex(0);
    pages->removeWidget(page);
    // It may be its own button that did.
    page->deleteLater();
    if (!fullscreen) showBars(true);
    grid->setFocus();
}

void MainWindow::showBars(bool shown) {
    menuBar()->setVisible(shown);
    toolbar->setVisible(shown && settings.toolbar());
    statusBar()->setVisible(shown && !playing);
}

void MainWindow::findSetupBios() {
    if (setupBios) {
        if (setupPage != nullptr) setupPage->setBios(setupBios);
        return;
    }
    if (setupPage != nullptr) setupPage->setBios({});
    // It comes back when the games are known.
    if (library.scanning() || findingBios) return;
    findingBios = true;
    checks.start([this, games = library.games()] {
        auto needed = neededBios(games, data);
        QMetaObject::invokeMethod(this, [this, needed = std::move(needed)] {
            findingBios = false;
            // More were found meanwhile.
            if (library.scanning()) return;
            setupBios = needed;
            if (setupPage != nullptr) setupPage->setBios(setupBios);
            else if (bigScreen->inSetup()) bigScreen->refresh();
        }, Qt::QueuedConnection);
    });
}

void MainWindow::linkDrive() {
    drive.link([](const QUrl& page) { return QDesktopServices::openUrl(page); });
}

void MainWindow::syncDrive(const catalog::GameSystem* system, bool asked) {
    if (!drive.available() || !drive.linked() || drive.linking() || drive.syncing()) return;
    // A game writes its saves while it runs.
    if (launches > 0) {
        if (asked) tell(tl("Close the game first: its saves are synced when it ends."), true);
        return;
    }
    // What was played before goes too.
    if (unsynced && system != unsyncedSystem) system = nullptr;
    DriveScope scope;
    if (system != nullptr) scope.onlySystem = QString::fromStdString(system->folder);
    for (const auto& id : settings.syncedStates()) {
        for (const auto& each : catalog::allSystems()) {
            if (QString::fromStdString(each.dbName) != id) continue;
            scope.states << QString::fromStdString(each.folder);
            for (const auto& config : each.cores) if (const auto* core = catalog::findCore(config.coreId)) scope.previews << QString::fromStdString(core->coreName);
        }
    }
    driveAsked = asked;
    driveDone = driveAll = 0;
    drive.sync(scope);
    showActivity();
}

void MainWindow::waitForDrive(const catalog::GameSystem* system, const QString& message) {
    waitingForDrive = true;
    WaitDialog waiting(message, text("skip"), this);
    waiting.setWindowTitle(NAME);
    waiting.setMinimumDuration(400);
    bool skipped = false;
    const auto skip = [this, &skipped] {
        skipped = true;
        drive.stop();
    };
    if (bigScreen->isOn()) {
        // Its own is instead of this one.
        waiting.reset();
        bigScreen->wait(message, text("skip"), skip, true);
    }
    QEventLoop loop;
    connect(&drive, &Drive::finished, &loop, &QEventLoop::quit);
    connect(&waiting, &WaitDialog::canceled, this, skip);
    connect(this, &MainWindow::activityChanged, &waiting, [&waiting](const QString&, int done, int all) { waiting.setDone(done, all); });
    // The one that is running may be long. If it's sending what was played, it only has to end.
    const bool sending = unsynced && system == unsyncedSystem;
    if (drive.syncing() && !sending) {
        drive.stop();
        loop.exec();
    }
    if (!skipped) {
        if (!drive.syncing()) syncDrive(system, false);
        // Playing can't depend on a slow connection.
        QTimer::singleShot(15000, &waiting, [this] { drive.stop(); });
        if (drive.syncing()) loop.exec();
    }
    bigScreen->endWait();
    waitingForDrive = false;
}

void MainWindow::importCovers() {
    // From the menu or the settings.
    const auto folder = QFileDialog::getExistingDirectory(frontWindow(), tl("Choose RetroArch's folder, or its thumbnails folder"), retroArchThumbnails());
    if (!folder.isEmpty()) importCoversFrom(folder);
}

void MainWindow::importCoversFrom(const QString& folder) {
    if (coversImport) return;
    coversImported = coversToImport = 0;
    const auto result = std::make_shared<CoversImport>();
    coversImport.reset(QThread::create([this, folder, result, places = QString::fromStdString(data.covers())] {
        *result = importRetroArchCovers(folder, places, stopCoversImport, [this](int done, int all) {
            QMetaObject::invokeMethod(this, [this, done, all] {
                coversImported = done;
                coversToImport = all;
                if (coversImport) showActivity();
            }, Qt::QueuedConnection);
        });
    }));
    connect(coversImport.get(), &QThread::finished, this, [this, result] {
        coversImport->wait();
        coversImport.reset();
        showActivity();
        covers.retry();
        if (closing) return;
        if (!result->found) return tell(tl("There's no artwork from RetroArch in that folder. It's in RetroArch's \"thumbnails\" folder."), true);
        QStringList lines {result->copied == 1 ? tl("Imported 1 picture.") : tl("Imported %1 pictures.").arg(result->copied)};
        if (result->kept > 0) lines << tl("%1 were already here, and weren't replaced.").arg(result->kept);
        if (result->failed == 0) return mention(lines.join(' '));
        lines << tl("%1 couldn't be copied. Is the disk full?").arg(result->failed);
        tell(lines.join("\n\n"), true);
    });
    coversImport->start();
    showActivity();
}

void MainWindow::chooseSaves(bool zip) {
    const auto source = zip ? QFileDialog::getOpenFileName(frontWindow(), tl("Choose the ZIP file with the saves"), {}, tl("ZIP files") + " (*.zip)")
                            : QFileDialog::getExistingDirectory(frontWindow(), tl("Choose the other emulator's folder, or the one with its saves"));
    if (!source.isEmpty()) importSaves(source);
}

void MainWindow::importSaves(const QString& source, const std::function<void()>& then) {
    if (launches > 0) {
        // It would write its own over them when it closes.
        tell(tl("Close the game first."));
        return;
    }
    const auto question = QDir::toNativeSeparators(source) + "\n\n" + tl("What they replace is kept next to them, as \".backup1\".");
    if (bigScreen->isOpen()) return bigScreen->ask(tl("Import the saves and states in this place?"), question, tl("Import"), [this, source, then] { doImportSaves(source, then); }, text("import_saves_confirm_warning"));
    if (confirm(frontWindow(), tl("Import saves"), tl("Import the saves and states in this place?") + '\n' + question, tl("Import"), text("import_saves_confirm_warning"))) doImportSaves(source, then);
}

void MainWindow::doImportSaves(const QString& source, const std::function<void()>& then) {
    // They go by its games.
    waitForScan();
    ImportResult result;
    const auto games = library.games();
    waitFor(tl("Importing saves..."), [&] {
        try {
            result = app::importSaves(source, data, library, games);
        } catch (const std::exception& problem) {
            logLine(std::string("Import: ") + problem.what());
            result.failed = true;
        }
    });

    QStringList lines;
    if (result.failed) lines << tl("Some saves couldn't be written. Is the disk full?");
    if (result.saves + result.states == 0) lines << tl("No saves were imported.");
    else lines << tl("Imported: %1 saves and %2 states.").arg(result.saves).arg(result.states);
    if (result.unknown > 0) lines << tl("%1 files are of no known system: put them in a folder named after it (\"gba\", \"psx\"...).").arg(result.unknown);
    if (result.skipped > 0) lines << tl("%1 files were skipped: older copies, or a format that can't be used.").arg(result.skipped);
    if (result.saves + result.states > 0) lines << tl("The saves they replaced are kept next to them, as \".backup1\".");
    if (then) then();
    tell(lines.join("\n\n"), result.failed);
}

void MainWindow::addFolder(const QString& folder) {
#ifdef _WIN32
    constexpr auto LETTERS = Qt::CaseInsensitive;
#else
    constexpr auto LETTERS = Qt::CaseSensitive;
#endif
    auto folders = settings.gameFolders();
    if (!folders.contains(folder, LETTERS)) folders << folder;
    settings.setGameFolders(folders);
    rescan();
}

void MainWindow::addGamesFolder() {
    const auto folder = QFileDialog::getExistingDirectory(this, tl("Choose your games folder"));
    if (!folder.isEmpty()) addFolder(folder);
}

void MainWindow::chooseGame() {
    QStringList patterns;
    for (const auto& extension : gameExtensions()) patterns << "*." + QString::fromStdString(extension);
    const auto path = QFileDialog::getOpenFileName(this, tl("Open game"), {}, tl("Games") + " (" + patterns.join(' ') + ");;" + tl("All files") + " (*)");
    if (!path.isEmpty()) openGame(path);
}

void MainWindow::showSettings(SettingsPage page) {
    SettingsDialog dialog(settings, data, drive, gamepads, playingSystem, hasTouch, this);
    connect(&dialog, &SettingsDialog::themeChanged, this, &MainWindow::updateTheme);
    connect(&dialog, &SettingsDialog::controlsMade, this, [this](ControlsPage* controls) {
        connect(controls, &ControlsPage::changed, this, &MainWindow::updateControls);
        auto* players = new PlayersPage(settings, keyboards, gamepads);
        controls->setPlayers(players);
        connect(players, &PlayersPage::changed, this, &MainWindow::updateControls);
        connect(player.get(), &Player::gamepadsChanged, players, &PlayersPage::setGamepads);
        connect(player.get(), &Player::gamepadUsed, players, &PlayersPage::showUsed);
        connect(&keyboards, &Keyboards::key, players, [players](const QString& id, SDL_Scancode, bool down) { if (down) players->showUsed(id); });
        connect(controls, &ControlsPage::listen, this, [this](const QString& gamepad) { player->listenTo(gamepad.toStdString()); });
        connect(player.get(), &Player::gamepadPressed, controls, &ControlsPage::gamepadPressed);
        connect(controls, &ControlsPage::watch, this, [this](const QString& gamepad) { player->watchGamepad(gamepad.toStdString()); });
        connect(player.get(), &Player::gamepadState, controls, &ControlsPage::gamepadState);
        connect(player.get(), &Player::gamepadsChanged, controls, &ControlsPage::setGamepads);
    });
    connect(&dialog, &SettingsDialog::foldersChanged, this, [this] { library.scan(folders()); updateEmptyText(); });
    connect(this, &MainWindow::activityChanged, &dialog, &SettingsDialog::showActivity);
    connect(this, &MainWindow::mentioned, &dialog, &SettingsDialog::mention);
    showActivity();
    connect(&dialog, &SettingsDialog::lookForGames, this, &MainWindow::rescan);
    connect(&library, &Library::scanFinished, &dialog, &SettingsDialog::updateBios);
    connect(&dialog, &SettingsDialog::checkBios, this, &MainWindow::checkBios);
    connect(&dialog, &SettingsDialog::runSetup, this, [this] { QTimer::singleShot(0, this, [this] { showSetup(true); }); });
    connect(&dialog, &SettingsDialog::coversChanged, this, &MainWindow::updateCovers);
    connect(&dialog, &SettingsDialog::downloadAllCovers, this, &MainWindow::downloadArtwork);
    connect(&dialog, &SettingsDialog::chooseSaves, this, &MainWindow::chooseSaves);
    connect(&dialog, &SettingsDialog::importCovers, this, &MainWindow::importCovers);
    connect(&dialog, &SettingsDialog::downloadAllCheats, this, &MainWindow::downloadCheats);
    connect(&dialog, &SettingsDialog::playChanged, this, &MainWindow::updatePlay);
    connect(&dialog, &SettingsDialog::resolutionChanged, this, &MainWindow::updateResolution);
    connect(&dialog, &SettingsDialog::checkForUpdates, this, [this] { checkForUpdates(true); });
    connect(&dialog, &SettingsDialog::linkDrive, this, &MainWindow::linkDrive);
    connect(&dialog, &SettingsDialog::syncDrive, this, [this] { syncDrive(nullptr, true); });
    connect(&dialog, &SettingsDialog::resetAll, this, &MainWindow::resetSettings);
    connect(&dialog, &SettingsDialog::controllerChanged, this, [this](const QString& key, const QString& name) {
        player->setController(key.toStdString(), name.toStdString());
    });
    connect(&dialog, &SettingsDialog::coreOptionChanged, this, [this](const QString& core, const QString& key, const QString& value) {
        player->setOption(core.toStdString(), {key.toStdString(), value.toStdString()});
    });
    if (page == SettingsPage::Controls) dialog.showControls();
    if (page == SettingsPage::Cores) dialog.showCores();
    dialog.exec();
}

void MainWindow::updateTheme() {
    applyTheme(settings.look());
    updateEmptyText();
    bigScreen->updateLook();
}

void MainWindow::updateCovers() {
    covers.setArtwork(settings.artwork(), settings.systemArtworks());
    covers.setDownloads(settings.downloadCovers());
    bigScreen->forgetCovers();
}

void MainWindow::resetSettings() {
    settings.reset();
    if (playingSystem != nullptr) {
        // The game that's open has them all again too. What was the default already changes nothing.
        const auto& core = playingSystem->cores.front().coreId;
        for (const auto& each : coreSettings(*playingSystem)) player->setOption(core, {each.setting.key, each.inCore(settings, each.chosen(settings))});
        for (const auto& each : controllerSettings(*playingSystem)) player->setController(each.key.toStdString(), each.chosen(settings).toStdString());
    }
    updateControls();
    updatePlay();
    updateCovers();
    detailsAction->setChecked(settings.details());
    toolbarAction->setChecked(settings.toolbar());
    toolbar->setVisible(settings.toolbar() && !fullscreen);
    updateView();
    updateTheme();
    bigScreen->updateViews();
}

/** Only for the game, and only when it matters which keyboard it is: gameKey() has the same keys, of all of them together. */
void MainWindow::keyOf(const QString& keyboardId, SDL_Scancode place, bool down) {
    if (!playing || keyboardGame || keyboardPlayers.empty()) return;
    if (down && (pages->currentWidget() != gamePage || QApplication::activeModalWidget() != nullptr || QApplication::activePopupWidget() != nullptr ||
                 (QGuiApplication::keyboardModifiers() & Qt::AltModifier) != 0)) return;
    const auto own = keyboardPlayers.find(keyboardId);
    if (own != keyboardPlayers.end() && own->second == Controls::NOBODY) return;
    SDL_Event event {};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.which = own != keyboardPlayers.end() ? Controls::keyboardOf(own->second) : 0;
    event.key.scancode = place;
    event.key.down = down;
    player->input(event);
}

/** The keys and buttons in the settings, to the game and the menus. */
void MainWindow::updateControls() {
    keyboard = settings.keyboard();
    keyboardPlayers.clear();
    for (const auto& [id, number] : settings.players()) if (id.startsWith(KEYBOARD_PLAYER)) keyboardPlayers[id.mid(KEYBOARD_PLAYER.size())] = number;
    player->setControls(settings.controls());
    for (size_t i = 0; i < keyedActions.size(); i++) {
        const auto& [action, does] = keyedActions[i];
        const auto& codes = keyboard.of(does);
        action->setText(keyedTexts[qsizetype(i)] + (codes.empty() ? QString() : '\t' + QString::fromStdString(keyName(codes.front())).replace('&', "&&")));
    }
    QStringList names;
    for (const auto does : {Action::SaveState, Action::LoadState}) {
        if (!keyboard.of(does).empty()) names << QString::fromStdString(keyName(keyboard.of(does).front())).replace('&', "&&");
    }
    slotMenu->setTitle(names.isEmpty() ? tl("State sl&ot for gamepads") : tl("State sl&ot for %1").arg(names.join(" + ")));
}

void MainWindow::showKeys() {
    QDialog dialog(this);
    dialog.setWindowTitle(tl("Keys"));
    auto* text = new QTextBrowser;
    text->setHtml(keysHelp(keyboard));
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::close);
    auto* layout = new QVBoxLayout(&dialog);
    layout->addWidget(text);
    layout->addWidget(buttons);
    dialog.resize(460, 620);
    dialog.exec();
}

std::shared_ptr<CheatStore> MainWindow::cheatsOfGame() {
    if (!cheatStore) {
        const auto* game = library.find(playingPath);
        cheatStore = std::make_shared<CheatStore>(data, *playingSystem, game != nullptr ? game->usualTitle : playingTitle, game != nullptr ? QStringList(game->coverName) : QStringList());
    }
    return cheatStore;
}

size_t MainWindow::sendCheats(const CheatStore& store) {
    std::vector<std::string> codes;
    // In the list's order, however they were turned on.
    for (const auto& cheat : store.cheats()) {
        if (std::ranges::any_of(cheatsOn, [&](const auto& on) { return lemuroid::cheats::sameCheat(on, cheat); })) codes.push_back(cheat.code);
    }
    const auto count = codes.size();
    player->setCheats(std::move(codes));
    return count;
}

void MainWindow::showContextMenu(const QPoint& place) {
    const auto index = grid->indexAt(place);
    if (!index.isValid()) return;
    const auto game = model->game(filter->mapToSource(index).row());
    QMenu menu;
    menu.setDefaultAction(menu.addAction(tl("Play"), this, [this, game] { openGame(game.path, game.system); }));
    menu.addAction(tl("Restart from the beginning"), this, [this, game] { openGame(game.path, game.system, true); });
    menu.addSeparator();
    menu.addAction(game.favorite ? tl("Remove from favorites") : tl("Add to favorites"), this, [this, game] { library.setFavorite(game.path, !game.favorite); });
    menu.addSeparator();
    menu.addAction(text(game.hasOwnName() ? "game_context_menu_custom_name_dialog_title" : "game_context_menu_add_custom_name") + "...", this, [this, game] {
        bool ok = false;
        const auto name = QInputDialog::getText(this, text("game_context_menu_custom_name_dialog_title"), tl("Name of %1").arg(game.usualTitle) + ":", QLineEdit::Normal, game.title, &ok);
        if (ok) library.setName(game.path, name);
    });
    if (game.hasOwnName()) menu.addAction(text("game_context_menu_remove_custom_name"), this, [this, game] { library.setName(game.path, {}); });
    menu.addAction(text("game_context_menu_add_custom_artwork") + "...", this, [this, game] {
        QStringList kinds;
        for (const auto& kind : QImageReader::supportedImageFormats()) kinds << "*." + QString::fromLatin1(kind);
        const auto picture = QFileDialog::getOpenFileName(this, tl("Artwork for %1").arg(game.title), {}, tl("Pictures") + " (" + kinds.join(' ') + ")");
        if (!picture.isEmpty() && !covers.setOwn(game, picture)) warn(this, tl("This picture can't be used:") + '\n' + QDir::toNativeSeparators(picture));
    });
    if (covers.hasOwn(game)) menu.addAction(text("game_context_menu_remove_custom_artwork"), this, [this, game] { covers.removeOwn(game); });
    menu.addSeparator();
    menu.addAction(tl("Show in its folder"), this, [game] { showInFolder(game.path); });
    menu.exec(grid->viewport()->mapToGlobal(place));
}

void MainWindow::showAbout() {
    AboutDialog(this).exec();
}

void MainWindow::setCoverSize(int size) {
    if (listView()) settings.setListCoverSize(size);
    else settings.setCoverSize(size);
    updateView();
    if (!sizeSlider->isVisible()) return;
    // Under its handle. Not a tooltip: Qt hides them when a button is pressed.
    QStyleOptionSlider option;
    option.initFrom(sizeSlider);
    option.minimum = sizeSlider->minimum();
    option.maximum = sizeSlider->maximum();
    option.sliderPosition = option.sliderValue = size;
    const auto handle = sizeSlider->style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, sizeSlider);
    sizeText->setText(QString("%1 px").arg(grid->shownSize()));
    sizeText->adjustSize();
    sizeText->move(sizeSlider->mapTo(sizeText->parentWidget(), QPoint(handle.center().x() - sizeText->width() / 2, sizeSlider->height() + 4)));
    sizeText->show();
    sizeText->raise();
    sizeTextTimer.start();
}

/** As far as it takes to see it: the grid's covers only change with its columns. */
void MainWindow::changeCoverSize(int by) {
    const int before = grid->shownSize();
    for (int last = -1; grid->shownSize() == before && last != sizeSlider->value();) {
        last = sizeSlider->value();
        sizeSlider->setValue(last + by);
    }
}

/** The one chosen at the side, for the settings. */
QString MainWindow::libraryPage() const {
    static const std::array PAGES = {"all", "favorites", "recent", "most-played", "discover", "systems"};
    const auto* item = sidebar->currentItem();
    return PAGES[item != nullptr ? size_t(item->data(KIND_ROLE).toInt()) : 0];
}

void MainWindow::setListView(bool on) {
    settings.setListView(libraryPage(), on);
    updateView();
    if (grid->currentIndex().isValid()) grid->scrollTo(grid->currentIndex());
}

/** The grid or the list, with the covers of its size. */
void MainWindow::updateView() {
    const bool list = listView();
    (list ? listAction : gridAction)->setChecked(true);
    const int size = list ? settings.listCoverSize() : settings.coverSize();
    {
        const QSignalBlocker quiet(sizeSlider);
        if (list) sizeSlider->setRange(50, 230);
        else sizeSlider->setRange(100, 280);
        sizeSlider->setValue(size);
    }
    grid->setView(list, size);
    detailsAction->setEnabled(list);
    details->setVisible(list && settings.details());
    updateDetails();
}

void MainWindow::updateDetails() {
    if (!listView() || !settings.details()) return;
    // There's always one to show.
    auto index = grid->currentIndex();
    if (!index.isValid()) index = filter->index(0, 0);
    details->show(index.isValid() ? &model->game(filter->mapToSource(index).row()) : nullptr);
}

// Games

bool MainWindow::keepsPlace() const { return settings.autoSave() && playingSystem != nullptr && playingSystem->cores.front().statesSupported; }

QString MainWindow::closingText() const {
    return keepsPlace() ? tl("It's saved first, and continues from here the next time.") : tl("Unsaved progress will be lost.");
}

bool MainWindow::mayClose() {
    return !playing || options.frames || confirm(this, tl("Close game"), tl("Close %1?").arg(playingTitle) + (keepsPlace() ? "\n\n" + closingText() : QString()), tl("Close"), keepsPlace() ? QString() : closingText());
}

void MainWindow::openGame(QString path, const catalog::GameSystem* system, bool fromStart, bool mayCloseOther) {
    // One is on its way: a second double-click.
    if (waitingForDrive || (launches > 0 && !playing) || (!mayCloseOther && !mayClose())) return;
    const auto* known = library.find(path);
    const auto* itsSystem = system != nullptr ? system : known != nullptr ? known->system : nullptr;
    const bool recent = drive.lastSync().isValid() && drive.lastSync().secsTo(QDateTime::currentDateTime()) < 60;
    if (launches == 0 && !options.frames && drive.linked()) {
        if (settings.autoSync() && itsSystem != nullptr && (!recent || drive.syncing())) waitForDrive(itsSystem, tl("Getting your saves from Google Drive..."));
        // Nothing writes the saves but the game from here on.
        else if (drive.syncing()) waitForDrive(nullptr, tl("Waiting for Google Drive..."));
    }
    Launch launch;
    openingPath = path;
    launch.path = QDir::fromNativeSeparators(path).toStdString();
    launch.system = system;
    launch.fromStart = fromStart;
    launch.turbo = settings.turbo(QFileInfo(path).fileName()).toStdString();
    launch.choices = settings.coreChoices();
    launch.dsUsername = settings.dsUsername().toStdString();
    launch.extraOptions = options.coreOptions;
    if (!options.frames) launch.prepare = [this](const GameFile& game) { if (game.core->id == "FBNEO") getFbneoCheats(game.fileName, data); };
    launch.touched = touched;
    launch.graphicsApi = settings.graphicsApi();
    launch.graphicsCard = settings.graphicsCard().toStdString();
    if (const auto* screen = view->screen(); screen != nullptr && screen->refreshRate() > 0) launch.refreshRate = float(screen->refreshRate());
    launches++;
    player->open(std::move(launch));
    uiSwitched = false;
    if (!options.frames) loading->begin();
}

void MainWindow::useScreen(GraphicsApi api, bool vsync) {
    const bool openGl = api == GraphicsApi::OpenGL;
    auto& screen = screens[{api, vsync || !openGl}];
    if (screen.view == nullptr) {
        screen.view = new GameView(openGl, vsync);
        screen.page = QWidget::createWindowContainer(screen.view);
        screen.page->setFocusPolicy(Qt::StrongFocus);
        pages->addWidget(screen.page);
        connectView(screen.view);
    }
    view = screen.view;
    gamePage = screen.page;
}

void MainWindow::connectView(GameView* made) {
    connect(made, &GameView::uncovered, this, [this] { player->drawAgain(); });
    connect(made, &GameView::resized, this, [this, made] {
        // The other one waits for a game of its own.
        if (made != view) return;
        const auto size = view->pixels();
        player->resize(size.width(), size.height(), view->density());
    });
    using bigscreen::Ui;
    // In the UI's pixels, and with its cursor.
    const auto toUi = [this](float x, float y, auto does) {
        if (std::exchange(cursorAway, false)) updateCursor();
        const auto size = view->pixels();
        player->withBigScreen([x = x * float(size.width()), y = y * float(size.height()), does](Ui& ui) { does(ui, x, y); });
    };
    connect(made, &GameView::hovered, this, [this, toUi](float x, float y) { if (bigScreen->takesInput()) toUi(x, y, [](Ui& ui, float x, float y) { ui.hover(x, y); }); });
    connect(made, &GameView::rightClicked, this, [this, toUi](float x, float y) { if (bigScreen->takesInput()) toUi(x, y, [](Ui& ui, float x, float y) { ui.optionsAt(x, y); }); });
    connect(made, &GameView::wheeled, this, [this, toUi](float x, float y, float lines) {
        if (bigScreen->takesInput()) toUi(x, y, [lines](Ui& ui, float x, float y) { ui.wheel(x, y, lines); });
    });
    connect(made, &GameView::mouse, this, [this, toUi](float x, float y, bool down, bool moved) {
        if (bigScreen->takesInput()) return toUi(x, y, [what = moved ? Ui::Pointer::Move : down ? Ui::Pointer::Down : Ui::Pointer::Up](Ui& ui, float x, float y) { ui.pointer(what, x, y); });
        SDL_Event event {};
        if (moved) {
            event.type = SDL_EVENT_MOUSE_MOTION;
            event.motion.x = x;
            event.motion.y = y;
            event.motion.state = down ? SDL_BUTTON_LMASK : 0;
        } else {
            event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
            event.button.button = SDL_BUTTON_LEFT;
            event.button.down = down;
            event.button.x = x;
            event.button.y = y;
        }
        player->input(event);
    });
    connect(made, &GameView::touched, this, [this, toUi](const std::vector<TouchPoint>& points, qint64 milliseconds) {
        if (!bigScreen->takesInput()) return player->touch(points, milliseconds);
        // Only the first finger.
        using Does = TouchPoint::Does;
        if (points.empty()) {
            uiFinger.reset();
            uiHold.stop();
            return toUi(0, 0, [](Ui& ui, float x, float y) { ui.pointer(Ui::Pointer::Cancel, x, y); });
        }
        for (const auto& point : points) {
            if (point.does == Does::Down && !uiFinger) {
                uiFinger = point.id;
                uiHold.start(QGuiApplication::styleHints()->mousePressAndHoldInterval());
            }
            if (uiFinger != point.id) continue;
            toUi(point.x, point.y, [what = point.does == Does::Down ? Ui::Pointer::Down : point.does == Does::Up ? Ui::Pointer::Up : Ui::Pointer::Move](Ui& ui, float x, float y) { ui.pointer(what, x, y); });
            if (point.does == Does::Up) {
                uiFinger.reset();
                uiHold.stop();
            }
        }
    });
    connect(made, &GameView::doubleClicked, this, [this] { if (playing && !bigScreen->takesInput() && !touchGame && !touchShown) switchUi(); });
    const auto follow = [this, made](QScreen* screen) {
        if (screen == nullptr) return;
        player->setRefreshRate(float(screen->refreshRate()));
        // One with another scale has other pixels for the same size.
        emit made->resized();
        // Its rate may be changed while the game plays.
        connect(screen, &QScreen::refreshRateChanged, made, [this, made, screen](qreal rate) {
            if (made->screen() == screen) player->setRefreshRate(float(rate));
        });
    };
    connect(made, &QWindow::screenChanged, this, [this, made, follow](QScreen* screen) {
        for (auto* each : QGuiApplication::screens()) disconnect(each, &QScreen::refreshRateChanged, made, nullptr);
        follow(screen);
    });
    follow(made->screen());
}

Screen MainWindow::getScreen(GraphicsApi api, const WantedOpenGl& openGl) {
    useScreen(api, openGl.vsync);
    // The library stays until its picture is there; with the size it will have.
    if (pages->currentWidget() != gamePage) gamePage->setGeometry(pages->rect());
    view->create();
    const auto size = view->pixels();
    Screen result {view, size.width(), size.height(), view->density()};
    if (api != GraphicsApi::OpenGL) return result;
    // Some cores only draw right in the kind they ask for. Without it, the other is the best there is.
    if (openGl.coreProfile) result.context = createContext(view, true, std::max(std::pair(3, 2), std::pair(int(openGl.version.first), int(openGl.version.second))));
    if (result.context == nullptr) result.context = createContext(view, false, {3, 0});
    if (result.context != nullptr) result.context->moveToThread(player.get());
    return result;
}

void MainWindow::gameStarted(const QString& path, const QString& systemId, const QString& title, bool usesKeyboard, bool fastForwards) {
    playing = true;
    paused = false;
    loading->end();
    uiStarting.invalidate();
    pages->setCurrentWidget(gamePage);
    gamePage->setFocus();
    keyboardGame = usesKeyboard;
    canFastForward = fastForwards;
    fastForwardLocked = fastForwardEnds = false;
    playingFile = QFileInfo(path).fileName();
    const auto* system = catalog::findSystemById(systemId.toStdString());
    touchGame = system != nullptr && system->hasTouchScreen;
    playingSystem = system;
    bigScreen->gameStarted();
    const auto* game = library.find(path);
    playingPath = game != nullptr ? path : QString();
    playingTitle = game != nullptr ? game->title : title;
    // Every game starts with its cheats off.
    cheatsOn.clear();
    setSlot(0);
    setWindowTitle(playingTitle + " - " + NAME);
    statusBar()->hide();
    if (!playingPath.isEmpty()) library.setPlayed(playingPath);
    if (settings.startFullscreen() && !uiSwitched && !options.frames && !closing && !bigScreen->isOn()) {
        setBigScreen(true);
        untilGameEnds = true;
    } else if (fullscreen) hintKeys(uiSwitched);
    updateCursor();
    updateActions();
    updatePlay();
    updateBackground();
    view->requestActivate();
}

void MainWindow::hintKeys(bool withUi) {
    // With the touch controls, their menu button is there to see.
    if (touched) return;
    // The menus went away with no hint of how to get them back.
    const auto& menu = keyboard.of(Action::Menu);
    const auto& leave = keyboard.of(Action::FullScreen);
    const auto padMenu = gamepads.empty() ? std::vector<int>() : settings.gamepad(QString::fromStdString(gamepads.front().id)).of(Action::Menu);
    std::string keys;
    // DOS games keep the keys for themselves, except with Ctrl; Ctrl+Escape is Windows'.
    if (!menu.empty()) keys = keyboardGame ? "Ctrl+" + keyName(menu.back()) : keyName(menu.front());
    if (!padMenu.empty()) keys = codeName(false, padMenu.front()).toStdString() + (keys.empty() ? "" : " / ") + keys;
    if (!keys.empty()) keys += ": " + tls("Menu");
    if (withUi) keys += (keys.empty() ? "" : "\n") + (leave.empty() ? "Alt+Enter" : keyName(leave.front())) + ": " + tls("Desktop UI");
    player->hint({"fullscreen", keys});
}

void MainWindow::gameStopped(qint64 seconds) {
    if (playing && !playingPath.isEmpty()) library.addPlayTime(playingPath, seconds);
    if (playing) {
        unsyncedSystem = !unsynced || unsyncedSystem == playingSystem ? playingSystem : nullptr;
        unsynced = true;
    }
    // None, for a test of the full-screen UI.
    if (launches > 0) launches--;
    const auto played = playingPath;
    playing = paused = keyboardGame = touchGame = false;
    setDisks(0, 0);

    playingPath.clear();
    playingSystem = nullptr;
    cheatStore.reset();
    bigScreen->gameStopped(played);
    updateActions();
    updatePlay();
    // Another game is starting in its place.
    if (launches > 0) return;
    loading->end();
    if (options.frames || closing) {
        close();
        return;
    }
    setWindowTitle(NAME);
    statusBar()->clearMessage();
    if (untilGameEnds) setBigScreen(false);
    if (!bigScreen->isOn()) {
        statusBar()->show();
        pages->setCurrentIndex(0);
        grid->setFocus();
    }
    updateCursor();
    if (settings.autoSync()) syncDrive(unsyncedSystem, false);
}

const catalog::GameSystem* MainWindow::askSystem(const QString& fileName, const std::vector<const catalog::GameSystem*>& systems) {
    if (options.frames || closing) return nullptr;
    if (bigScreen->isOn()) {
        // A gamepad can answer there, once this game is over.
        bigScreen->chooseSystem(openingPath, systems);
        return nullptr;
    }
    loading->end();
    QStringList names;
    for (const auto* system : systems) names << systemName(*system);
    bool ok = false;
    const auto chosen = QInputDialog::getItem(this, NAME, tl("Which system is this game for?") + '\n' + fileName + "\n\n" + tl("Games in a folder named after their system (\"PSX\", \"Dreamcast\") open without asking."), names, 0, false, &ok);
    if (ok) loading->begin();
    return ok ? systems[size_t(names.indexOf(chosen))] : nullptr;
}

// Keys

bool MainWindow::eventFilter(QObject* object, QEvent* event) {
    const auto type = event->type();
    if (type == QEvent::TouchBegin) setTouched(true);
    else if ((type == QEvent::MouseMove || type == QEvent::MouseButtonPress) && static_cast<QMouseEvent*>(event)->source() == Qt::MouseEventNotSynthesized) setTouched(options.touch);
    // What is dropped on the game or the full-screen UI, which are a window in this one.
    if (type >= QEvent::DragEnter && type <= QEvent::Drop && qobject_cast<GameView*>(object) != nullptr) {
        if (type == QEvent::DragEnter) dragEnterEvent(static_cast<QDragEnterEvent*>(event));
        else if (type == QEvent::DragMove) dragMoveEvent(static_cast<QDragMoveEvent*>(event));
        else if (type == QEvent::DragLeave) dragLeaveEvent(static_cast<QDragLeaveEvent*>(event));
        else dropEvent(static_cast<QDropEvent*>(event));
        return true;
    }
    // The menus are away, but not their shortcuts: a game would start over the setup.
    if (type == QEvent::Shortcut && setupPage != nullptr && QApplication::activeModalWidget() == nullptr) return true;
    if (type == QEvent::KeyPress && object->isWindowType() && bigScreen->takesInput() && QApplication::activeModalWidget() == nullptr && QApplication::activePopupWidget() == nullptr) {
        const auto& key = *static_cast<QKeyEvent*>(event);
        // Escape is its Back.
        if (key.key() != Qt::Key_Escape && fullscreenKey(key)) return true;
        cursorAway = true;
        updateCursor();
        bigScreen->key(key);
        return true;
    }
    // Keys arrive at a window first, then at the part of it that has the focus: once is enough.
    if ((type == QEvent::KeyPress || type == QEvent::KeyRelease) && object->isWindowType() && playing && pages->currentWidget() == gamePage &&
        QApplication::activeModalWidget() == nullptr && QApplication::activePopupWidget() == nullptr) {
        if (gameKey(*static_cast<QKeyEvent*>(event), type == QEvent::KeyPress)) return true;
    } else if (type == QEvent::KeyPress && object->isWindowType() && !playing && QApplication::activeModalWidget() == nullptr &&
               QApplication::activePopupWidget() == nullptr) {
        // The library, or a game that is starting.
        if (fullscreenKey(*static_cast<QKeyEvent*>(event)) || launches > 0) return true;
    } else if (type == QEvent::KeyRelease && object->isWindowType() && playing) {
        // Pressed in the game, let go over a menu.
        gameKey(*static_cast<QKeyEvent*>(event), false);
    }
    return QMainWindow::eventFilter(object, event);
}

bool MainWindow::gameKey(const QKeyEvent& event, bool down) {
    if (!playing) return false;
    const bool control = (event.modifiers() & Qt::ControlModifier) != 0, alt = (event.modifiers() & Qt::AltModifier) != 0;
    // DOS games get them all, unless Ctrl is held.
    const bool everyKey = keyboardGame && !control && !paused;
    // Except the one for full screen.
    if (down && fullscreenKey(event)) return true;
    if (down && !event.isAutoRepeat() && !everyKey && shortcut(event)) return true;
    // Whatever is let go reaches the game: Ctrl or Alt may not have been held when it was pressed.
    const auto pressed = toSdl(event, down);
    const auto* action = keyboard.find(pressed.key.scancode);
    if (!down && !event.isAutoRepeat() && action != nullptr && *action == Action::FastForward) run(*action, false);
    const bool forMenu = alt && !everyKey;
    // Else keyOf() gives them.
    const bool together = keyboardGame || keyboardPlayers.empty();
    if (together && !event.isAutoRepeat() && !(down && forMenu)) player->input(pressed);
    return !forMenu;
}

bool MainWindow::fullscreenKey(const QKeyEvent& event) {
    const bool enter = event.key() == Qt::Key_Return || event.key() == Qt::Key_Enter;
    const bool alt = (event.modifiers() & Qt::AltModifier) != 0;
    const auto* action = keyboard.find(toSdl(event, true).key.scancode);
    // A letter chosen for it is also for writing, in the search and in DOS.
    const bool chosen = !alt && action != nullptr && *action == Action::FullScreen &&
                        ((playing && !keyboardGame) || event.text().isEmpty() || !event.text().front().isPrint());
    if (!(alt && enter) && !chosen && !(event.key() == Qt::Key_Escape && fullscreen && !playing)) return false;
    if (!event.isAutoRepeat()) switchUi();
    return true;
}

bool MainWindow::shortcut(const QKeyEvent& event) {
    if ((event.modifiers() & Qt::AltModifier) != 0) return false;
    if ((event.modifiers() & Qt::ControlModifier) != 0) {
        // The picture is a window of its own: the menus' shortcuts may not see its keys.
        const QKeySequence keys(event.keyCombination());
        for (auto* action : actions()) {
            if (!action->shortcut().isEmpty() && action->shortcut() == keys && action->isEnabled()) {
                action->trigger();
                return true;
            }
        }
    }
    const auto* action = keyboard.find(toSdl(event, true).key.scancode);
    // Turbo is held together with the game's keys: they look at it (see Controls).
    if (action == nullptr || !isShortcut(*action) || *action == Action::Turbo) return false;
    keysUsed = true;
    run(*action, true);
    return true;
}

/** One of the app's shortcuts, from the keyboard or a gamepad. */
void MainWindow::run(Action action, bool down) {
    if (action == Action::FastForward) {
        if (!down || !paused) player->setFastForward(down);
        if (down) fastForwardEnds = fastForwardLocked && !paused;
        else if (std::exchange(fastForwardEnds, false) && fastForwardLocked) lockFastForward(false);
        return;
    }
    if (!down) return;
    switch (action) {
        case Action::Menu: bigScreen->showMenu(); break;
        case Action::FastForwardToggle: lockFastForward(!fastForwardLocked); break;
        case Action::Pause: setPaused(!paused); break;
        case Action::SaveState: player->saveState(slot); break;
        case Action::LoadState: player->loadState(slot); break;
        case Action::NextSlot:
            setSlot((slot + 1) % lemuroid::saves::MAX_STATES);
            player->tell({"save", tl("State slot %1").arg(slot + 1).toStdString()});
            break;
        case Action::NextFilter: nextFilter(); break;
        case Action::ShowFps: setFpsMode((settings.fpsMode() + 1) % int(fpsModes().size())); break;
        case Action::NextDisc:
            if (disks > 1) player->changeDisk((disk + 1) % disks);
            else player->tell({"disc", tls("This game has a single disc")});
            break;
        case Action::Screenshot: player->saveScreenshot(); break;
        case Action::Mute: setMuted(!muted); break;
        case Action::Cheats: bigScreen->showCheats(); break;
        case Action::FullScreen: switchUi(); break;
        default: break;
    }
}

void MainWindow::lockFastForward(bool lock) {
    fastForwardLocked = lock && canFastForward;
    player->lockFastForward(fastForwardLocked);
    // On, its sign shows for as long as it lasts.
    if (!canFastForward) player->tell({"fast", tls("This system has no fast-forward")});
    updateActions();
}

void MainWindow::setMuted(bool mute) {
    muted = mute;
    updatePlay();
    updateActions();
    // Off, its sign shows for as long as it lasts.
    if (!muted) player->tell({"sound", tls("Sound on")});
}

void MainWindow::setSlot(int chosen) {
    slot = chosen;
    slotActions->actions().at(slot)->setChecked(true);
}

void MainWindow::setDisks(int current, int all) {
    disk = current;
    if (all != disks) {
        disks = all;
        diskMenu->clear();
        for (int i = 0; i < disks; i++) {
            auto* action = diskMenu->addAction(tl("Disc %1").arg(i + 1), this, [this, i] { player->changeDisk(i); });
            action->setCheckable(true);
            diskActions->addAction(action);
        }
    }
    diskMenu->menuAction()->setVisible(disks > 1);
    if (discButton != nullptr) discButton->setVisible(playing && disks > 1);
    if (disk < diskActions->actions().size()) diskActions->actions().at(disk)->setChecked(true);
}

std::vector<StateSlot> MainWindow::stateSlots(bool toLoad) const {
    const auto file = playingFile.toStdString();
    const auto states = QString::fromStdString(data.states(playingSystem->folder)) + '/';
    const auto* core = catalog::findCore(playingSystem->cores.front().coreId);
    const auto pictures = QString::fromStdString(data.previews(core->coreName) + '/' + file);
    const auto place = [&](int number, const QString& name, const std::string& stateName) {
        const QFileInfo state(states + QString::fromStdString(stateName));
        const bool used = state.exists();
        const auto preview = previewFile(pictures, number);
        return StateSlot {number, name, used ? QLocale().toString(state.lastModified(), QLocale::ShortFormat) : tl("Empty"),
                          used && QFileInfo::exists(preview) ? preview : QString(), used};
    };
    std::vector<StateSlot> all;
    const auto name = lemuroid::saves::autoSaveName(file);
    all.push_back(place(Session::AUTOSAVE, tl("Autosave"), name));
    for (int i = 1; toLoad && i <= lemuroid::saves::MAX_AUTOSAVE_BACKUPS; i++) {
        const auto earlier = place(Session::earlierAutoSave(i), tl("Earlier autosave %1").arg(i), lemuroid::saves::backupName(name, i));
        if (earlier.used) all.front().earlier.push_back(earlier);
    }
    for (int i = 0; i < lemuroid::saves::MAX_STATES; i++) all.push_back(place(i, tl("State %1").arg(i + 1), lemuroid::saves::slotName(file, i)));
    // Only the empty ones, or only the autosave.
    for (auto& state : all) state.choosable = toLoad ? state.used : state.slot != Session::AUTOSAVE;
    return all;
}

void MainWindow::editTouchControls() {
    if (!playing || playingSystem == nullptr) return;
    const auto* controller = player->controller();
    if (controller == nullptr) return;
    const auto orientation = [this] { return view->width() > view->height() ? lemuroid::touch::Orientation::Landscape : lemuroid::touch::Orientation::Portrait; };
    TouchDialog dialog(settings, *controller, orientation(), canFastForward, this);
    connect(&dialog, &TouchDialog::changed, this, &MainWindow::updatePlay);
    // The screen was turned: the other way has a place of its own.
    connect(view, &GameView::resized, &dialog, [&dialog, orientation, before = orientation()] { if (orientation() != before) dialog.reject(); });
    player->showTouchControls();
    seen = true;
    dialog.exec();
    seen = false;
    updateBackground();
}

void MainWindow::setPaused(bool pause) {
    paused = pause;
    player->setPaused(pause);
    updateActions();
}

bool MainWindow::event(QEvent* event) {
    // A dialog opened or closed over it.
    if (event->type() == QEvent::WindowBlocked || event->type() == QEvent::WindowUnblocked) {
        behindDialog = event->type() == QEvent::WindowBlocked;
        updateBackground();
    }
    return QMainWindow::event(event);
}

void MainWindow::changeEvent(QEvent* event) {
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::WindowStateChange) {
        updateBackground();
#ifndef _WIN32
        // The window manager has its own keys for it: they change the UI too. It may still be on its way.
        QTimer::singleShot(0, this, [this] { if (!leaving && fullscreen != isFullScreen() && !isMinimized()) setBigScreen(isFullScreen()); });
#endif
        if (fullscreenAction != nullptr) fullscreenAction->setChecked(fullscreen);
    }
}

void MainWindow::updateBackground() {
    if (!player) return;
    const bool away = QGuiApplication::applicationState() != Qt::ApplicationActive;
    // A game that keeps running behind doesn't keep keys held that were let go elsewhere.
    if (away) player->releaseKeys();
    player->setInFront(!away && !behindDialog && !isMinimized());
    player->setInBackground((away && settings.pauseInBackground()) || behindDialog || isMinimized(), seen);
}

/** The filter in use: of the system that is being played, if it has its own. */
void MainWindow::setFilter(const QString& chosen) {
    const auto system = playingSystem != nullptr ? QString::fromStdString(playingSystem->dbName) : QString();
    if (!system.isEmpty() && !settings.systemFilter(system).isEmpty()) settings.setSystemFilter(system, chosen);
    else settings.setFilter(chosen);
    updatePlay();
}

QString MainWindow::currentFilter() const {
    const auto own = playingSystem != nullptr ? settings.systemFilter(QString::fromStdString(playingSystem->dbName)) : QString();
    return own.isEmpty() ? settings.filter() : own;
}

void MainWindow::setFpsMode(int mode) {
    settings.setFpsMode(mode);
    updatePlay();
}

void MainWindow::updateResolution() {
    if (playingSystem == nullptr) return;
    for (const auto& each : coreSettings(*playingSystem)) {
        const auto chosen = each.chosen(settings);
        if (!each.setting.resolutions.empty() && chosen == lemuroid::coreoptions::GENERAL) player->setOption(playingSystem->cores.front().coreId, {each.setting.key, each.inCore(settings, chosen)});
    }
}

void MainWindow::updatePlay() {
    const auto filter = currentFilter();
    for (auto* action : filterActions->actions()) if (action->data().toString() == filter) action->setChecked(true);
    systemFilterAction->setVisible(playingSystem != nullptr);
    if (playingSystem != nullptr) {
        systemFilterAction->setText(tl("&Only for %1").arg(systemName(*playingSystem).replace('&', "&&")));
        systemFilterAction->setChecked(!settings.systemFilter(QString::fromStdString(playingSystem->dbName)).isEmpty());
    }
    qualityActions->actions().at(settings.hdQuality())->setChecked(true);
    for (auto* action : speedActions->actions()) if (action->data().toInt() == settings.fastForwardSpeed()) action->setChecked(true);
    qualityMenu->setEnabled(filter == "hd");
    fpsActions->actions().at(settings.fpsMode())->setChecked(true);
    auto play = settings.play();
    play.muted = muted;
    player->setPlay(play);
    chooseMicrophone(settings.microphone().toStdString());
}

void MainWindow::showActivity() {
    QString text;
    int done = 0, all = 0;
    if (updateAsked) {
        text = app::text("update_checking");
    } else if (library.scanning()) {
        text = gamesFound > 0 ? tl("Looking for games: %1").arg(gamesFound) : tl("Looking for games");
        done = filesScanned;
        all = filesToScan;
    } else if (drive.syncing()) {
        text = tl("Syncing with Google Drive");
        done = driveDone;
        all = driveAll;
    } else if (coversImport) {
        text = tl("Importing artwork...");
        done = coversImported;
        all = coversToImport;
    } else if (cheatsDone < cheatsAll) {
        text = tl("Downloading cheats: %1 of %2").arg(cheatsDone).arg(cheatsAll);
        done = cheatsDone;
        all = cheatsAll;
    } else if (coversDone < coversAll) {
        text = tl("Downloading covers: %1 of %2").arg(coversDone).arg(coversAll);
        done = coversDone;
        all = coversAll;
    }
    activity->setActivity(text, done, all);
    bigScreen->setActivity(text, done, all);
    emit activityChanged(text, done, all);
}

void MainWindow::nextFilter() {
    const auto& all = videoFilters();
    size_t next = 0;
    for (size_t i = 0; i < all.size(); i++) if (all[i].first == currentFilter()) next = (i + 1) % all.size();
    setFilter(all[next].first);
    player->tell({"filter", (tl("Video filter") + ": " + all[next].second).toStdString()});
}

void MainWindow::switchUi() {
    // The game that is starting goes where the user went.
    uiSwitched = launches > 0 && !playing;
    setBigScreen(!bigScreen->isOn());
}

void MainWindow::setFullscreen(bool full) {
    if (full == fullscreen) return;
    fullscreen = full;
    if (!fullscreen) player->hint({});
    const bool known = isFullScreen();
    if (full) {
        // The app may be closed from here.
        if (!options.frames && !known) settings.setWindowGeometry(saveGeometry());
        wasMaximized = isMaximized();
        showBars(false);
        showFullScreen();
    } else {
        showBars(true);
        // Qt thinks that it already left, and would do nothing: this reminds it.
        if (!known) showFullScreen();
        if (wasMaximized) showMaximized();
        else showNormal();
    }
    // The menu bar may have had the keyboard.
    if (playing && !behindDialog) {
        gamePage->setFocus();
        view->requestActivate();
    }
    logLine(std::string("Full screen ") + (full ? "on" : "off") + ": " + std::to_string(width()) + "x" + std::to_string(height()) +
            (full == isFullScreen() ? "" : ", but Qt says otherwise") + (full || known ? "" : " (Qt had lost track of it)"));
    updateCursor();
    updateActions();
}

void MainWindow::start() {
    // At once in full screen: some window managers undo it when it comes while the window is appearing.
    if (options.bigScreen || (settings.startBigScreen() == 2 && !options.frames && options.game.empty())) setBigScreen(true);
    else show();
}

void MainWindow::setBigScreen(bool on) {
    const bool wasForGame = std::exchange(untilGameEnds, false);
    if (on == bigScreen->isOn()) return;
    // It goes on in the other one.
    const bool inSetup = setupPage != nullptr || bigScreen->inSetup();
    if (setupPage != nullptr) closeSetup();
    if (inSetup) QTimer::singleShot(0, this, [this] { showSetup(setupAgain); });
    if (on) {
        cursorAway = true;
        // Not as the app starts.
        bigScreen->start(isVisible() && running.hasExpired(STARTING) ? std::optional(placeShown()) : std::nullopt);
        // The library never shows in full screen, not even for a moment.
        if (!playing) {
            pages->setCurrentWidget(blankPage);
            uiStarting.start();
        }
        setFullscreen(true);
        if (!playing && !options.frames) loading->begin();
        if (playing) hintKeys(true);
        updateBackground();
    } else {
        bigScreen->stop(!wasForGame);
        setFullscreen(false);
        if (!playing) {
            pages->setCurrentIndex(0);
            grid->setFocus();
            if (launches > 0) loading->begin();
            else loading->end();
        }
    }
    updateCursor();
    updateActions();
}

QWidget* MainWindow::frontWindow() {
    auto* dialog = QApplication::activeModalWidget();
    return dialog != nullptr ? dialog : this;
}

void MainWindow::tell(const QString& text, bool problem) {
    if (bigScreen->isOpen()) return bigScreen->tell(text);
    auto* parent = frontWindow();
    if (problem) warn(parent, text);
    else QMessageBox::information(parent, NAME, text);
}

void MainWindow::mention(const QString& text, int forMs) {
    statusBar()->showMessage(text, forMs);
    bigScreen->toast(text);
    emit mentioned(text);
}

QString MainWindow::resettingText() { return tl(RESETTING); }

/** Hidden in full screen, except for touch screens. */
void MainWindow::updateCursor() {
    // On Linux a finger takes the cursor with it.
    const bool finger = touched && !options.touch, used = touchGame || touchShown;
    const bool ui = bigScreen->takesInput();
    view->setCursor(finger || (ui ? cursorAway : fullscreen && !used) ? Qt::BlankCursor : Qt::ArrowCursor);
}

void MainWindow::setTouched(bool now) {
    hasTouch |= now;
    if (std::exchange(touched, now) != now) updateCursor();
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (!fullscreen && !options.frames) settings.setWindowGeometry(saveGeometry());
    settings.setSplitter(splitter->saveState());
    // Closes once the game is saved: a frozen core can't stop the window from answering.
    if (launches > 0) {
        event->ignore();
        if (!closing) {
            if (!mayClose()) return;
            // It ended meanwhile.
            if (launches == 0) return void(QTimer::singleShot(0, this, &QWidget::close));
            closing = true;
            closingFor.start();
            player->closeGame();
            // A question about the game that was starting.
            if (auto* dialog = QApplication::activeModalWidget()) dialog->close();
        } else if (closingFor.elapsed() > 5000 && confirm(this, NAME, tl("The game isn't answering. Close it without saving?"), tl("Close")) && launches > 0) {
            logLine("Closed by the user: the game didn't answer");
            settings.save();
            std::_Exit(1);
        }
        return;
    }
    if (waitingForDrive) return event->ignore();
    // The game that has just ended, for the other devices.
    if (unsynced && settings.autoSync() && drive.linked() && !options.frames) {
        event->ignore();
        QTimer::singleShot(0, this, [this] {
            waitForDrive(unsyncedSystem, tl("Sending your saves to Google Drive..."));
            unsynced = false;
            close();
        });
        return;
    }
    // Closing takes away what the full-screen UI draws in, from another thread: it stops first.
    if (!undrawn) {
        event->ignore();
        if (std::exchange(leaving, true)) return;
        player->leaveWindow();
        bigScreen->stop(false);
        player->stopBigScreen();
        return;
    }
    event->accept();
    QCoreApplication::exit(anyFailed ? 1 : 0);
}

bool MainWindow::takesDrop(QDropEvent& event) const {
    const auto urls = event.mimeData()->urls();
    if (urls.isEmpty() || !urls.first().isLocalFile() || bigScreen->isWaiting() || setupPage != nullptr) {
        event.ignore();
        return false;
    }
    // Never a move, even with Shift held: that would delete the game from its folder.
    event.setDropAction(Qt::CopyAction);
    event.accept();
    return true;
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
    if (!takesDrop(*event)) return;
    const auto& dragged = *event->mimeData();
    showDropLabel(dragged, QFileInfo(dragged.urls().first().toLocalFile()).isDir() ? tl("Add to %1") : tl("Open in %1"));
}

void MainWindow::dragMoveEvent(QDragMoveEvent* event) { takesDrop(*event); }
void MainWindow::dragLeaveEvent(QDragLeaveEvent*) { clearDropLabel(); }

void MainWindow::dropEvent(QDropEvent* event) {
    clearDropLabel();
    if (!takesDrop(*event)) return;
    // Once the drop has ended: until then the other program waits, and the cursor shows it as refused.
    QTimer::singleShot(0, this, [this, path = event->mimeData()->urls().first().toLocalFile()] { openDropped(path); });
}

void MainWindow::openDropped(const QString& path) {
    if (bigScreen->isWaiting()) return;
    // The keyboard is still the other program's.
    activateWindow();
    if (QFileInfo(path).isDir()) {
        addFolder(path);
        return bigScreen->toast(tl("Looking for games..."));
    }
    if (!bigScreen->isOpen()) return openGame(path);
    if (playing) return bigScreen->askToOpen(path);
    // A question or a list over the library isn't answered any more.
    if (launches == 0) bigScreen->closeMenu();
    openGame(path);
}

} // namespace app
