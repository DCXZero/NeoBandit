// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <SDL3/SDL.h>

#include <QImage>
#include <QMutex>
#include <QThread>
#include <QThreadPool>
#include <QWaitCondition>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "cheats/cheats.h"
#include "controls.h"
#include "bigscreen/ui.h"
#include "coreoptions/coreoptions.h"
#include "datafolder.h"
#include "framequeue.h"
#include "menubuttons.h"
#include "overlay.h"
#include "session.h"
#include "systemstats.h"
#include "touchcontrols.h"
#include "vulkanstarts.h"
#include "vulkanwindow.h"

namespace libretrodroid { class VulkanGraphics; struct VulkanWindow; }

class QOpenGLContext;
class QWindow;

namespace app {

/** The user's choices for every game, at any moment. */
struct PlaySettings {
    VideoFilter filter;
    /** By system (its database name): those with a filter of their own. */
    std::map<std::string, VideoFilter> systemFilters;
    /** Of maxFps: with no vertical sync, and as many in fast-forward as the computer can. No game reaches it. */
    static constexpr unsigned UNCAPPED = 1000;
    /** Pictures a second; 0: as many as the screen shows. */
    unsigned maxFps = 0;
    /** More would only be work for the computer: it's too fast to see. */
    unsigned fastForwardFps() const { return maxFps == 0 ? 60 : maxFps == UNCAPPED ? UNCAPPED : std::min(maxFps, 60u); }
    /** 0 to 1; and how much of it is left in fast-forward. */
    float volume = 1, fastForwardVolume = 1;
    bool muted = false;
    unsigned fastForwardSpeed = 4;
    /** 0 (none) to 1. */
    float rumble = 0;
    AutoSave autoSave;
    enum class Fps { Off, Simple, Detailed } fps = Fps::Off;
    bool fpsOnRight = false;
    /** The picture's colors around it. */
    bool immersive = false;
    /** Made when there is one to save. */
    std::string screenshots;
    TouchSettings touch;

    const VideoFilter& filterFor(const lemuroid::catalog::GameSystem& system) const {
        const auto own = systemFilters.find(system.dbName);
        return own != systemFilters.end() ? own->second : filter;
    }
};

/** The picture of a state. [game]: the previews' folder and the game's file. [slot]: Session's. */
QString previewFile(const QString& game, int slot);

/** What a game needs to start. */
struct Launch {
    std::string path;
    /** Known from the library; null: found from the file. */
    const lemuroid::catalog::GameSystem* system = nullptr;
    GraphicsApi graphicsApi = GraphicsApi::OpenGL;
    /** Vulkan's, by its name; empty: the fastest one. */
    std::string graphicsCard;
    float refreshRate = 60;
    /** Not from its autosave, which stays as an earlier one. */
    bool fromStart = false;
    /** The user touched the screen to start it. */
    bool touched = false;
    /** Its buttons with turbo on (see turboChanged). */
    std::string turbo;
    /** What DS games call the player; empty: the console's own. */
    std::string dsUsername;
    /** The user's core settings, every core's. */
    std::vector<lemuroid::coreoptions::StoredValue> choices;
    /** It goes on after the graphics card's driver crashed: the window isn't told. */
    bool again = false;
    /** Set over everything, for tests. */
    std::vector<lemuroid::catalog::CoreVariable> extraOptions;
    /** Before the game starts, on the player's thread (it gets FBNeo's cheats). */
    std::function<void(const GameFile&)> prepare;
};

/** Where a game is drawn. */
struct Screen {
    QWindow* window = nullptr;
    int width = 0, height = 0;
    /** See TouchControls::resize. */
    float density = 1;
    /** New for each game, so nothing one core leaves behind reaches the next. The player deletes it.
     *  Null: for Vulkan, or the driver can't. */
    QOpenGLContext* context = nullptr;
};
/** The OpenGL a core asks for. */
struct WantedOpenGl {
    bool coreProfile = false;
    std::pair<unsigned, unsigned> version;
    /** Its pictures wait for the screen. */
    bool vsync = true;
};
/** Gets the window ready for a game, on its thread: for Vulkan when there's no [openGl]. */
using GetScreen = std::function<Screen(const std::optional<WantedOpenGl>& openGl)>;

/** What the full-screen UI is drawn with while no game runs. */
struct BigScreenGraphics {
    GraphicsApi api = GraphicsApi::OpenGL;
    std::string card;
    float refreshRate = 60;
    bool operator==(const BigScreenGraphics&) const = default;
};

/**
 * The thread games run on: the core, its picture, sound and controllers are only touched here. The
 * window's thread asks for things with the functions below, which return at once, and hears back
 * through the signals.
 */
class Player : public QThread {
    Q_OBJECT

public:
    Player(const DataFolder& data, std::string coresFolder, AskSystem ask, GetScreen getScreen);
    /** Saves the running game and ends the thread. */
    ~Player() override;

    void open(Launch launch);
    void closeGame();

    /** A key, or the mouse with its place in the window from 0 to 1. */
    void input(const SDL_Event& event);
    /** Fingers on the game. Empty: the system took them all. */
    void touch(std::vector<TouchPoint> points, int64_t milliseconds);
    /** The touch controls, to change their place. */
    void showTouchControls();
    void setControls(ControlsConfig config);
    /** gamepadPressed() tells the next button of this kind of gamepad; empty: enough. The game gets none
     *  meanwhile. */
    void listenTo(const std::string& gamepadId);
    /** gamepadState() tells what this kind of gamepad does; empty: enough. The game and the app's shortcuts
     *  get nothing meanwhile. */
    void watchGamepad(const std::string& gamepadId);
    void setPaused(bool paused);
    /** The keyboard went elsewhere: nothing stays held. */
    void releaseKeys();
    /** The app isn't in front, or one of its windows is over the game: it waits. [lit]: not darkened, to see what a window changes in it. */
    void setInBackground(bool background, bool lit);
    /** While its key is held; and [lock]: until it's turned off, or the game ends. */
    void setFastForward(bool held);
    void lockFastForward(bool lock);
    /** For the game that runs and the next ones. */
    void setPlay(PlaySettings settings);
    void setOption(const std::string& coreId, const lemuroid::catalog::CoreVariable& option);
    /** [key]: the settings', see ControllerTypes. */
    void setController(const std::string& key, const std::string& name);
    /** The first player's now; null: no game. From any thread. */
    const lemuroid::catalog::ControllerConfig* controller() const { return firstController; }
    /** The cheats that are on, for as long as the game runs. */
    void setCheats(std::vector<std::string> codes);
    /** Asks for the core's options: they come in options(). */
    void askOptions();
    void saveState(int slot);
    /** [slot]: or one of Session's autosaves. */
    void loadState(int slot);
    /** From 0. */
    void changeDisk(int disk);
    /** Of the game's picture. */
    void saveScreenshot();
    void reset();
    /** [density]: see TouchControls::resize. */
    void resize(int width, int height, float density);
    /** The window was uncovered: a paused game has no next picture to fill it with. */
    void drawAgain();
    void setRefreshRate(float rate);
    /** Shows a line of text over the picture for a moment. */
    void tell(Notice notice);
    /** The same, but long enough to learn it, and next to any other. Empty: takes it away. */
    void hint(Notice notice);

    /** Saves and closes the game, waiting for it at most this long: the computer is turning off. */
    void closeNow(int milliseconds);

    /** Starts the graphics card's driver ahead of the first game or full-screen UI, which would wait for it. */
    void wakeGraphics(GraphicsApi api, const std::string& card);
    /** The full-screen UI, in the place of the library, and over a game for its menu. [host]: it must be there until the thread ends.
     *  [onlyMenu]: only over the game that is running; it goes with it. */
    void startBigScreen(bigscreen::Host& host, bigscreen::Fonts fonts, BigScreenGraphics graphics, bool onlyMenu);
    /** bigScreenStopped() tells when. */
    void stopBigScreen();
    /** Before stopBigScreen(): the window goes too, and nothing may be left that draws on it. */
    void leaveWindow();
    /** For it, on its thread. Nothing if it isn't on. */
    void withBigScreen(std::function<void(bigscreen::Ui&)> what);
    /** The app is in front, with no window of its own over it: the UI takes the gamepads. */
    void setInFront(bool front);

    /** For tests: ends each game after this many frames, saving its picture. */
    void stopAfter(unsigned frames, const std::string& screenshot);

signals:
    /** The picture is about to show. */
    void started(const QString& path, const QString& systemId, const QString& title, bool usesKeyboard, bool fastForwards);
    /** The game ended, or never started. [seconds]: time played. */
    void stopped(qint64 seconds);
    void failed(const QString& message);
    /** A gamepad was plugged in or taken out. */
    void gamepadsChanged(const std::vector<app::Controls::Gamepad>& gamepads);
    void gamepadPressed(int code);
    void gamepadState(const app::Controls::GamepadState& state);
    /** While watchGamepad() watches: a button of this one (Controls::Gamepad::key), of any kind, was pressed. */
    void gamepadUsed(const QString& key);
    /** One of the app's shortcuts, on a gamepad. */
    void shortcut(app::Action action, bool down);
    /** The touch controls came or went. */
    void touchControlsShown(bool shown);
    /** The game's buttons with turbo on, to give them back the next time. */
    void turboChanged(const QString& path, const QString& buttons);
    /** The disc in the console, from 0, and how many the game has. */
    void disksChanged(int current, int all);
    /** A gamepad was used in the full-screen UI. */
    void bigScreenUsed();
    /** The full-screen UI has something in the window; false: it can't be drawn here. */
    void bigScreenReady(bool works);
    /** The full-screen UI doesn't draw any more, or it didn't. */
    void bigScreenStopped();
    /** The button for the full-screen UI, with neither it nor a game. */
    void bigScreenWanted();
    void options(const std::vector<lemuroid::cheats::fbneo::Variable>& variables, const std::vector<lemuroid::catalog::CoreVariable>& values);

protected:
    void run() override;

private:
    void post(std::function<void()> command);
    void runCommands(int wait);
    void handleGamepads();
    /** The full-screen UI shows the buttons of the gamepad in use. */
    void updateButtons();
    void sendCheats();
    void doOpen(const Launch& launch);
    void doClose();
    /** The window for the game, and its OpenGL if it isn't drawn with Vulkan. */
    void useScreen(const std::optional<WantedOpenGl>& openGl);
    /** The graphics card's driver crashed. */
    bool graphicsCrashed() const;
    /** The game goes on, or is closed if the driver doesn't come back. */
    void recoverGraphics();
    void forgetTexts();
    /** All that a game uses, but for telling that it ended. */
    void unload();
    void updatePause();
    /** A message, for a few seconds. */
    void show(Notice notice);
    void updateFastForward();
    void lookAtArcadeButtons();
    void applyControllers();
    std::atomic<const lemuroid::catalog::ControllerConfig*> firstController = nullptr;
    void drawFrame();
    void drawTexts();
    void applySound();
    void applyRumble();
    std::string fpsText(double seconds, uint32_t emulated, uint32_t pictures, double gameFps);
    void present();
    libretrodroid::Graphics& graphics() const;
    /** The window, ready for Vulkan with this graphics card; null: it's OpenGL's turn. */
    std::shared_ptr<const libretrodroid::VulkanWindow> vulkanScreen(GraphicsApi api, const std::string& card);
    /**
     * The one of the whole app, for the full-screen UI and the games whose cores don't draw with Vulkan themselves. Made
     * again for each, some drivers and the programs that draw over games crash sooner or later (NVIDIA's overlay), and it's slow.
     */
    std::shared_ptr<libretrodroid::VulkanGraphics> vulkanGraphics(std::shared_ptr<const libretrodroid::VulkanWindow> window);
    /** With no game. */
    void runBigScreen();
    bool startBigScreenGraphics();
    void dropBigScreenGraphics();
    /** It has the buttons: there's no game, or its menu is over it. */
    bool bigScreenShown() const { return ui && ui->isShown(); }
    void recoverBigScreen();
    void updateStatus();
    void takeScreenshot();
    /** To the tests' file. */
    void saveScreen();
    /** The game's picture as it's seen, without the bars at its sides nor our texts. */
    QImage picture();
    /** Of a state (Session's slots), for the lists of them. */
    void savePreview(int slot);
    void tellDisks();

    const DataFolder& data;
    const std::string coresFolder;
    const AskSystem ask;
    const GetScreen getScreen;

    QMutex lock;
    QWaitCondition wake;
    std::deque<std::function<void()>> commands;

    // Only for the player's thread from here on.
    bool quit = false;
    /** The running game's window. */
    QWindow* surface = nullptr;
    /** Null: it's drawn with Vulkan. */
    std::unique_ptr<QOpenGLContext> context;
    /** The one Vulkan uses. Not known until a game wants it, and another one if the user chooses it. */
    std::optional<VulkanCard> vulkanHere;
    VulkanStarts vulkanStarts;
    std::string chosenCard;
    /** The running game's, with what the user changed since. */
    Launch launched;
    /** Goes before the game's first message. */
    std::string crashNews;
    /** OpenGL's way to say that the graphics card's driver crashed; null: it has none. */
    GLenum (QOPENGLF_APIENTRYP graphicsReset)() = nullptr;
    std::optional<std::chrono::steady_clock::time_point> lastCrash;
    /** OpenGL's pictures on their way to the screen. */
    FrameQueue frameQueue;
    std::unique_ptr<Session> session;
    /** The full-screen UI, when it's on. */
    std::unique_ptr<bigscreen::Ui> ui;
    BigScreenGraphics uiWith;
    bool uiOnlyMenu = false;
    /** Its own; null while a game runs. */
    std::shared_ptr<libretrodroid::Graphics> uiGraphics;
    bool uiWithVulkan = false;
    /** See vulkanGraphics(); null: not made yet. With the window and graphics card that it's for. */
    std::shared_ptr<libretrodroid::VulkanGraphics> vulkan;
    unsigned long long vulkanOn = 0;
    std::string vulkanFor;
    bool leaving = false;
    MenuButtons menuButtons;
    bool inFront = true;
    /** What it drew is new for the window. */
    bool uiNew = false;
    std::chrono::steady_clock::time_point clockTime {}, batteryTime {};
    int battery = -1;
    std::unique_ptr<Controls> controls;
    std::unique_ptr<TouchControls> touchControls;
    bool touchShown = false;
    /** Does what their buttons ask for, and tells whether they're shown. */
    void lookAtTouch();
    Overlay messageText, hintText, centerText {36}, speedText, mutedText, fpsOverlay {50}, shade;
    /** Pictures being written. */
    QThreadPool writers;
    /** state-previews/<core>/<game>. */
    QString previews;
    PlaySettings play;
    QString path;
    SystemStats stats;
    /** Who made the graphics card's driver, as OpenGL says it, or its name. */
    std::string graphicsVendor;
    int width = 0, height = 0;
    float density = 1;

    bool listening = false;
    std::string watched;
    std::optional<Controls::GamepadState> lastSeen;
    std::vector<std::string> cheats;
    /** The window has just appeared or changed: what's drawn may not be seen yet, so what stands still is drawn again until then. */
    std::chrono::steady_clock::time_point settledAt {};
    void unsettle();
    bool pausedByUser = false, inBackground = false, paused = false, redraw = false;
    /** Paused, but the game changed (a state was loaded): one frame shows it. */
    bool runOnce = false;
    bool fastForward = false, fastHeld = false, fastLocked = false;
    bool lit = false;
    struct Timed {
        Notice notice;
        std::chrono::steady_clock::time_point start, end;

        void show(Notice what, std::chrono::seconds time);
        bool shown() const { return !notice.text.empty(); }
        /** Its time is over: it's gone. */
        bool ends(std::chrono::steady_clock::time_point now);
        float opacity(std::chrono::steady_clock::time_point now) const;
    };
    Timed message, keysHint;

    std::chrono::steady_clock::time_point playingSince;
    std::chrono::steady_clock::duration played {};

    /** Watches that the screen really sets the pace. */
    float refreshRate = 60;
    bool vsync = true;
    /** The running game's, since it started. */
    bool uncapped = false;
    /** The last one used in the full-screen UI. */
    SDL_JoystickID uiGamepad = 0;
    unsigned framesTimed = 0;
    uint32_t emulatedBefore = 0, picturesBefore = 0;
    std::string fpsLine;
    std::chrono::steady_clock::time_point lastPresent;
    std::chrono::steady_clock::time_point timingStart;

    std::optional<unsigned> frameLimit;
    unsigned framesRun = 0;
    std::string screenshot;
};

} // namespace app
