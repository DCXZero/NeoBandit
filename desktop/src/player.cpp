// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "player.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QLocale>
#include <QOpenGLContext>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSemaphore>
#include <QWindow>

#include <cmath>
#include <memory>
#include <stdexcept>

#include "environment.h"
#include "gl.h"
#include "graphics/opengl/glgraphics.h"
#include "graphics/vulkan/vulkangraphics.h"
#include "input/controllers.h"
#include "libretrodroid.h"
#include "platform_sdl.h"
#include "remapfile.h"
#include "screenslayout.h"
#include "texts.h"
#include "translate.h"
#include "vulkanwindow.h"

using libretrodroid::LibretroDroid;
using std::chrono::steady_clock;

namespace app {

namespace {

/** The long side of the states' pictures. */
constexpr int PREVIEW_SIZE = 400;
constexpr std::chrono::seconds MESSAGE_TIME {3}, HINT_TIME {12};

/** With the library on the screen. */
constexpr std::chrono::minutes VULKAN_KEPT {2};
/** How often, and every how many milliseconds, a crashed driver is asked whether it's back. */
constexpr int CRASH_TRIES = 10, CRASH_WAIT = 500;
constexpr const char* GRAPHICS_LOST = later("The graphics card's driver stopped working, so the game was closed.\n"
                                      "If it happens again, update the driver, or change what draws the games in Settings, Video and sound.");

LibretroDroid& engine() { return LibretroDroid::getInstance(); }

} // namespace

static std::string sinceText(steady_clock::time_point start) {
    return std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(steady_clock::now() - start).count()) + " ms";
}

Player::Player(const DataFolder& data, std::string coresFolder, AskSystem ask, GetScreen getScreen)
        : data(data), coresFolder(std::move(coresFolder)), ask(std::move(ask)), getScreen(std::move(getScreen)), vulkanStarts(data.vulkanFile()) {
    setObjectName(QStringLiteral("Game"));
    start(QThread::HighPriority);
}

Player::~Player() {
    post([this] { quit = true; });
    wait();
    writers.waitForDone();
}

// The window's side

void Player::post(std::function<void()> command) {
    QMutexLocker guard(&lock);
    commands.push_back(std::move(command));
    wake.wakeOne();
}

void Player::open(Launch launch) {
    post([this, launch = std::move(launch)] { doOpen(launch); });
}

void Player::closeGame() { post([this] { doClose(); }); }

void Player::closeNow(int milliseconds) {
    const auto done = std::make_shared<QSemaphore>();
    post([this, done] {
        doClose();
        done->release();
    });
    done->tryAcquire(1, milliseconds);
}

void Player::releaseKeys() {
    post([this] { if (session) controls->releaseKeys(); });
    setFastForward(false);
}

void Player::input(const SDL_Event& event) {
    post([this, event] {
        if (!session) return;
        const bool button = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP;
        if (touchControls->shown() && (button || event.type == SDL_EVENT_MOUSE_MOTION)) {
            using Does = TouchPoint::Does;
            const TouchPoint point = button ? TouchPoint {TouchPoint::MOUSE, event.button.down ? Does::Down : Does::Up, event.button.x, event.button.y}
                                            : TouchPoint {TouchPoint::MOUSE, Does::Move, event.motion.x, event.motion.y};
            touchControls->touch(point, int64_t(SDL_GetTicks()), paused);
            return lookAtTouch();
        }
        if (paused) return;
        if (controls->plays(event)) touchControls->otherUsed(true);
        controls->handle(event);
    });
}

void Player::touch(std::vector<TouchPoint> points, int64_t milliseconds) {
    post([this, points = std::move(points), milliseconds] {
        if (!session) return;
        if (points.empty()) touchControls->releaseAll();
        for (const auto& point : points) touchControls->touch(point, milliseconds, paused);
        lookAtTouch();
    });
}

void Player::showTouchControls() {
    post([this] {
        if (!session) return;
        touchControls->show();
        lookAtTouch();
    });
}

void Player::lookAtTouch() {
    const auto wants = touchControls->takeWants();
    if (wants.menu) emit shortcut(Action::Menu, true);
    if (wants.fastForward && session) emit shortcut(Action::FastForwardToggle, true);
    if (std::exchange(touchShown, touchControls->shown()) == touchControls->shown()) return;
    redraw = true;
    // About the keyboard.
    if (touchShown) keysHint = {};
    emit touchControlsShown(touchShown);
}

void Player::setControls(ControlsConfig config) {
    post([this, config = std::move(config)] {
        controls->setConfig(config);
        updateButtons();
        emit gamepadsChanged(controls->gamepads());
    });
}

void Player::listenTo(const std::string& gamepadId) {
    post([this, gamepadId] {
        // What was pressed until now isn't the answer.
        SDL_FlushEvents(SDL_EVENT_GAMEPAD_AXIS_MOTION, SDL_EVENT_GAMEPAD_BUTTON_UP);
        controls->listen(gamepadId);
        listening = !gamepadId.empty();
    });
}

void Player::watchGamepad(const std::string& gamepadId) {
    post([this, gamepadId] {
        watched = gamepadId;
        lastSeen.reset();
    });
}

void Player::setPaused(bool pause) {
    post([this, pause] { pausedByUser = pause; updatePause(); });
}

void Player::setInBackground(bool background, bool nowLit) {
    post([this, background, nowLit] {
        inBackground = background;
        if (std::exchange(lit, nowLit) != nowLit) redraw = true;
        updatePause();
    });
}

void Player::setFastForward(bool held) {
    post([this, held] { fastHeld = held; updateFastForward(); });
}

void Player::lockFastForward(bool lock) {
    post([this, lock] {
        fastLocked = lock;
        // Its sign comes and goes also while paused.
        redraw = true;
        updateFastForward();
    });
}

void Player::updateFastForward() {
    if (!session) return;
    const bool fast = (fastHeld || fastLocked) && !paused && session->game().system->fastForwardSupport;
    if (fast == fastForward) return;
    fastForward = fast;
    framesTimed = 0;
    engine().setFrameSpeed(fast ? play.fastForwardSpeed : 1);
    applySound();
}

void Player::setPlay(PlaySettings settings) {
    post([this, settings = std::move(settings)] {
        const auto before = std::exchange(play, settings);
        if (play.fps == PlaySettings::Fps::Detailed && session) stats.start(graphicsVendor);
        else stats.stop();
        if (play.fps != before.fps) fpsLine.clear();
        redraw = true;
        touchControls->setSettings(play.touch);
        if (!session) return;
        const auto& system = *session->game().system;
        if (play.filterFor(system) != before.filterFor(system)) session->setFilter(play.filterFor(system));
        session->setAutoSave(play.autoSave);
        engine().setImmersiveMode(play.immersive);
        engine().setMaxFps(play.maxFps, play.fastForwardFps());
        if (play.maxFps != before.maxFps) framesTimed = 0;
        if (fastForward) engine().setFrameSpeed(play.fastForwardSpeed);
        applySound();
        applyRumble();
    });
}

void Player::applySound() { engine().setAudioVolume(play.muted ? 0 : play.volume * (fastForward ? play.fastForwardVolume : 1)); }

void Player::applyRumble() {
    const bool on = play.rumble > 0 && session->game().config->rumbleSupported;
    engine().setRumbleEnabled(on);
    if (!on) for (int player = 0; player < Controls::PLAYERS; player++) controls->rumble(player, 0, 0);
}

void Player::setController(const std::string& key, const std::string& name) {
    post([this, key, name] {
        if (!session || !session->chooseController(key, name)) return;
        applyControllers();
        // For when the game starts again by itself.
        std::erase_if(launched.choices, [&](const auto& choice) { return choice.preferenceKey == key; });
        launched.choices.push_back({key, name});
        redraw = true;
    });
}

/** What the session has now, to those that play with it. */
void Player::applyControllers() {
    controls->setControllers(session->controllers());
    const auto first = session->controllers().find(0);
    firstController = first != session->controllers().end() ? first->second : nullptr;
    touchControls->setController(firstController);
}

void Player::setOption(const std::string& coreId, const lemuroid::catalog::CoreVariable& option) {
    post([this, coreId, option] {
        if (!session || session->game().core->id != coreId) return;
        const auto key = lemuroid::coreoptions::resolveKey(option.key, session->game().fileName);
        const auto set = [this](const std::string& name, const std::string& value) {
            engine().updateVariable({name, value, ""});
            launched.extraOptions.push_back({name, value});
        };
        set(key, option.value);
        if (key == "melonds_screen_layout1") set("melonds_screen_layout2", std::string(otherLayout(option.value)));
    });
}

void Player::setCheats(std::vector<std::string> codes) {
    post([this, codes = std::move(codes)] {
        if (!session) return;
        cheats = codes;
        sendCheats();
    });
}

void Player::sendCheats() {
    const auto taken = lemuroid::cheats::codesForCore(session->game().core->id, cheats);
    engine().setCheats(taken);
    logLine("Cheats on: " + std::to_string(cheats.size()));
}

void Player::askOptions() {
    post([this] {
        std::vector<lemuroid::cheats::fbneo::Variable> variables;
        std::vector<lemuroid::catalog::CoreVariable> values;
        if (session) {
            for (const auto& variable : engine().getVariables()) {
                variables.push_back({variable.key, variable.description});
                values.push_back({variable.key, variable.value});
            }
        }
        emit options(variables, values);
    });
}

void Player::saveState(int slot) {
    post([this, slot] {
        if (!session) return;
        const bool saved = session->saveState(slot);
        if (saved) savePreview(slot);
        show(saved ? Notice {"save", tl("Saved state %1").arg(slot + 1).toStdString()} : Notice {"warning", tls("State not saved"), true});
    });
}

void Player::loadState(int slot) {
    post([this, slot] {
        if (!session) return;
        const int before = Session::sessionsBefore(slot);
        const bool automatic = slot == Session::AUTOSAVE;
        const bool loaded = session->loadState(slot);
        // Some cores forget them.
        if (loaded && !cheats.empty()) sendCheats();
        runOnce = loaded;
        if (loaded) tellDisks();
        const auto text = before > 0 ? tl(loaded ? "Loaded earlier autosave %1" : "Earlier autosave %1 can't be loaded").arg(before)
                        : automatic ? tl(loaded ? "Loaded autosave" : "The autosave couldn't be loaded")
                                    : tl(loaded ? "Loaded state %1" : "State %1 can't be loaded").arg(slot + 1);
        show({loaded ? "load" : "warning", text.toStdString(), !loaded});
    });
}

void Player::changeDisk(int disk) {
    post([this, disk] {
        if (!session || !session->changeDisk(disk)) return;
        tellDisks();
        show({"disc", tl("Disc %1").arg(disk + 1).toStdString()});
    });
}

void Player::tellDisks() { emit disksChanged(engine().currentDisk(), engine().availableDisks()); }

void Player::saveScreenshot() {
    post([this] {
        if (!session) return;
        // Characters that files can't have on Windows.
        static const QRegularExpression forbidden(R"([\\/:*?"<>|])");
        auto name = QString::fromStdString(session->game().title()).replace(forbidden, "_");
        name += QDateTime::currentDateTime().toString(" yyyy-MM-dd HH-mm-ss-zzz");
        writers.start([this, image = picture(), folder = QString::fromStdString(play.screenshots), name] {
            QDir().mkpath(folder);
            tell(image.save(folder + '/' + name + ".png") ? Notice {"camera", tls("Screenshot saved")} : Notice {"warning", tls("The screenshot couldn't be saved"), true});
        });
    });
}

void Player::reset() {
    post([this] {
        if (!session) return;
        engine().reset();
        if (!cheats.empty()) sendCheats();
        runOnce = true;
    });
    tell({"reset", tls("Restart")});
}

void Player::tell(Notice notice) {
    post([this, notice = std::move(notice)] { show(notice); });
}

void Player::hint(Notice notice) {
    post([this, notice = std::move(notice)] {
        keysHint.show(notice, HINT_TIME);
        redraw = true;
    });
}

void Player::Timed::show(Notice what, std::chrono::seconds time) {
    notice = std::move(what);
    start = steady_clock::now();
    end = start + time;
}

bool Player::Timed::ends(steady_clock::time_point now) {
    if (!shown() || now <= end) return false;
    notice = {};
    return true;
}

float Player::Timed::opacity(steady_clock::time_point now) const {
    const std::chrono::duration<float> since = now - start, left = end - now;
    return std::clamp(std::min(since.count() / 0.1f, left.count() / 0.3f), 0.0f, 1.0f);
}

void Player::show(Notice notice) {
    if (!session) {
        if (ui) ui->toast(notice.text);
        return;
    }
    message.show(std::move(notice), MESSAGE_TIME);
    redraw = true;
}

void Player::resize(int newWidth, int newHeight, float newDensity) {
    if (newWidth <= 0 || newHeight <= 0) return;
    post([this, newWidth, newHeight, newDensity] {
        width = newWidth;
        height = newHeight;
        density = newDensity;
        touchControls->resize(width, height, density);
        if (session) engine().onSurfaceChanged(unsigned(width), unsigned(height));
        unsettle();
    });
}

void Player::drawAgain() {
    post([this] { unsettle(); });
}

void Player::unsettle() {
    // A single picture could be lost, and in the full-screen UI the next one may only come when the clock changes.
    settledAt = steady_clock::now() + std::chrono::seconds(2);
    redraw = true;
}

void Player::setRefreshRate(float rate) {
    post([this, rate] {
        if (rate <= 0 || std::abs(rate - refreshRate) < 0.01f) return;
        launched.refreshRate = refreshRate = rate;
        framesTimed = 0;
        if (session && vsync) engine().setScreenRefreshRate(rate);
    });
}

void Player::stopAfter(unsigned frames, const std::string& picture) {
    post([this, frames, picture] { frameLimit = frames; screenshot = picture; });
}

void Player::wakeGraphics(GraphicsApi api, const std::string& card) {
    post([this, api, card] {
        // Not after it crashed the app twice, whatever was chosen: the app would never open.
        if (session || ui || vulkanHere || api == GraphicsApi::OpenGL || !vulkanStarts.begin()) return;
        const auto starting = steady_clock::now();
        wakeVulkan(cardChoice(card));
        vulkanStarts.cancel();
        logLine("The graphics driver took " + sinceText(starting));
    });
}

void Player::startBigScreen(bigscreen::Host& host, bigscreen::Fonts fonts, BigScreenGraphics graphics, bool onlyMenu) {
    post([this, &host, fonts, graphics = std::move(graphics), onlyMenu] {
        // Its game may have just ended.
        if (onlyMenu && !session) return;
        uiOnlyMenu = onlyMenu;
        if (!ui) {
            ui = std::make_unique<bigscreen::Ui>(host, fonts, QGuiApplication::isRightToLeft());
            ui->setInGame(session != nullptr);
            updateButtons();
            clockTime = batteryTime = {};
        } else if (graphics != uiWith) dropBigScreenGraphics();
        uiWith = graphics;
    });
}

void Player::stopBigScreen() {
    post([this] {
        if (ui) {
            dropBigScreenGraphics();
            ui.reset();
            updatePause();
            redraw = true;
        }
        emit bigScreenStopped();
    });
}

void Player::leaveWindow() {
    post([this] {
        leaving = true;
        if (!uiGraphics && !session) vulkan.reset();
    });
}

void Player::withBigScreen(std::function<void(bigscreen::Ui&)> what) {
    post([this, what = std::move(what)] {
        if (!ui) return;
        const bool before = ui->isShown();
        what(*ui);
        if (ui->isShown() == before) return;
        // Over a game, which waits for it.
        menuButtons.releaseAll();
        updatePause();
        redraw = true;
    });
}

void Player::setInFront(bool front) {
    post([this, front] {
        inFront = front;
        menuButtons.releaseAll();
    });
}

// The game's side

void Player::run() {
    // About 10 ms of sound at a time.
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
#ifndef _WIN32
    // PipeWire's own way takes one of those at each of its turns, however long they are (longer in virtual
    // machines): parts of the sound were missing. Through PulseAudio's, which it has too, it takes what it needs.
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "pulseaudio,pipewire,alsa");
#endif
    // SDL would keep the app from ending when the system asks it to.
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    // Gamepads work with no SDL window, and come and go from a thread that isn't the main one.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
    const auto starting = steady_clock::now();
    if (!SDL_Init(SDL_INIT_GAMEPAD)) logLine(std::string("No gamepads: ") + SDL_GetError());
    // More gamepads than the ones SDL knows by itself. Steam's and the user's own (SDL_GAMECONTROLLERCONFIG) still come first.
    if (QFile known(":/gamecontrollerdb.txt"); known.open(QIODevice::ReadOnly)) {
        addKnownGamepads(known.readAll().toStdString());
    }
    // Without sound the game still plays.
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) logLine(std::string("No sound: ") + SDL_GetError());
    // Without PulseAudio's: SDL's own size, as long as PipeWire's usual turn.
    const auto* driver = SDL_GetCurrentAudioDriver();
    if (driver != nullptr && std::string_view(driver) == "pipewire") SDL_ResetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES);
    logLine("Gamepads and sound took " + sinceText(starting));
    controls = std::make_unique<Controls>();
    touchControls = std::make_unique<TouchControls>(*controls);

    while (!quit) {
        if ((session || uiGraphics) && steady_clock::now() < settledAt && surface->isExposed()) redraw = true;
        const bool menu = bigScreenShown() && (redraw || ui->needsDraw() || (!session && (!uiGraphics || frameLimit)));
        const bool idle = !menu && (!session || (paused && !redraw && !message.shown() && !keysHint.shown()));
        // Wakes now and then for gamepads that come and go; often when a button of theirs can do something.
        // Before the keys and gamepads: the frame knows the newest ones.
        if (session && !paused) engine().waitForStep();
        runCommands(!idle ? 0 : listening || !watched.empty() || (bigScreenShown() && inFront && controls->hasGamepad()) ? 8 : session && !inBackground ? 30 : ui ? 250 : 1000);
        if (quit) break;
        handleGamepads();
        if (!session) {
            if (ui) runBigScreen();
            // A laptop's graphics card can't sleep with it.
            else if (vulkan && steady_clock::now() - lastPresent > VULKAN_KEPT) vulkan.reset();
            continue;
        }
        if (bigScreenShown()) updateStatus();
        if (!paused || redraw || (bigScreenShown() && ui->needsDraw())) {
            redraw = false;
            drawFrame();
            if (graphicsCrashed()) recoverGraphics();
        } else {
            // Paused with a message to take away later.
            const auto now = steady_clock::now();
            const bool ended = message.ends(now), hintEnded = keysHint.ends(now);
            if (ended || hintEnded) redraw = true;
            if (ended || hintEnded || message.shown() || keysHint.shown()) QThread::msleep(watched.empty() && !bigScreenShown() ? 50 : 10);
        }
        if (session && frameLimit && framesRun >= *frameLimit) {
            if (!screenshot.empty()) takeScreenshot();
            doClose();
        }
    }
    doClose();
    dropBigScreenGraphics();
    vulkan.reset();
    ui.reset();
    touchControls.reset();
    controls.reset();
    SDL_Quit();
}

void Player::updateButtons() {
    if (!ui || ui->hasKeyboard()) return;
    const auto all = controls->gamepads();
    // Not used yet, or gone: the first one's.
    ui->setButtons(all.empty() ? "keyboard" : SDL_GetGamepadFromID(uiGamepad) == nullptr ? all.front().style : controls->styleOf(uiGamepad));
}

void Player::handleGamepads() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (!watched.empty()) if (const auto used = controls->used(event); !used.empty()) emit gamepadUsed(QString::fromStdString(used));
        if (event.type == SDL_EVENT_GAMEPAD_ADDED || event.type == SDL_EVENT_GAMEPAD_REMOVED) {
            controls->handle(event);
            updateButtons();
            emit gamepadsChanged(controls->gamepads());
        } else if (listening) {
            if (const auto code = controls->pressed(event)) {
                listening = false;
                emit gamepadPressed(*code);
            }
        } else if (bigScreenShown() && watched.empty()) {
            if (!inFront) continue;
            if (const auto used = controls->used(event); !used.empty()) ui->deviceUsed(used);
            if (ui->isTesting()) {
                menuButtons.releaseAll();
                continue;
            }
            auto button = menuButtons.pressed(event, steady_clock::now());
            // What opened it closes it too.
            if (session) if (const auto known = controls->shortcut(event); known && known->first == Action::Menu) button = known->second ? std::optional(bigscreen::Button::Menu) : std::nullopt;
            if (!button) continue;
            uiGamepad = event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION ? event.gaxis.which : event.gbutton.which;
            ui->setButtons(controls->styleOf(uiGamepad));
            ui->press(*button);
            emit bigScreenUsed();
        } else if (!session && watched.empty()) {
            if (inFront && event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && event.gbutton.button == SDL_GAMEPAD_BUTTON_GUIDE) emit bigScreenWanted();
        } else if (session && watched.empty()) {
            // Pause also works while paused, but not with another window in front.
            if (const auto known = controls->shortcut(event); known && !(paused && inBackground)) {
                // The menu it may open shows its buttons.
                if (known->first == Action::Menu) {
                    uiGamepad = event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION ? event.gaxis.which : event.gbutton.which;
                    if (ui) ui->setButtons(controls->styleOf(uiGamepad));
                }
                emit shortcut(known->first, known->second);
            }
            else if (!paused) {
                if (controls->plays(event)) touchControls->otherUsed(false);
                controls->handle(event);
            }
        }
    }
    if (!bigScreenShown() || !inFront || listening) menuButtons.releaseAll();
    else if (const auto again = menuButtons.repeated(steady_clock::now())) ui->press(*again);
    if (bigScreenShown()) if (const auto shown = ui->gamepadShown(); !shown.empty() || ui->isTesting()) ui->setGamepad(inFront ? controls->stateOf(shown) : Controls::GamepadState());
    if (watched.empty()) return;
    if (const auto now = controls->stateOf(watched); now != lastSeen) {
        lastSeen = now;
        emit gamepadState(now);
    }
}

void Player::runCommands(int wait) {
    std::deque<std::function<void()>> batch;
    {
        QMutexLocker guard(&lock);
        if (wait > 0 && commands.empty()) wake.wait(&lock, static_cast<unsigned long>(wait));
        batch.swap(commands);
    }
    for (auto& command : batch) command();
}

void Player::doOpen(const Launch& launch) {
    doClose();
    if (ui && uiGraphics) {
        // Its last picture stays until the game's first one.
        ui->toast(tls("Starting..."));
        runBigScreen();
    }
    dropBigScreenGraphics();
    if (!launch.again) played = {};
    bool withVulkan = false;
    const bool automatic = launch.graphicsApi == GraphicsApi::Automatic;
    const auto* chosen = launch.system;
    try {
        auto game = openGameFile(launch.path, data, ask, chosen);
        if (!game) {
            emit stopped(std::chrono::duration_cast<std::chrono::seconds>(played).count());
            return;
        }
        chosen = game->system;
        if (launch.prepare) launch.prepare(*game);
        uncapped = play.maxFps == PlaySettings::UNCAPPED;
        vsync = !uncapped && QSurfaceFormat::defaultFormat().swapInterval() > 0;
        refreshRate = launch.refreshRate;
        logLine("Screen: " + std::to_string(refreshRate) + " Hz, vsync " + (vsync ? "on" : "off"));

        const auto* system = game->system;
        // Asked for while the core loads.
        ::Environment::getInstance().setUsername(game->core->id == "MELONDS" ? launch.dsUsername : std::string());
        const auto window = vulkanScreen(launch.graphicsApi, launch.graphicsCard);
        engine().useVulkan(window);
        auto extraOptions = launch.extraOptions;
        // It draws with what its option says, which is OpenGL in the app's defaults.
        if (window && game->core->id == "CITRA") extraOptions.insert(extraOptions.begin(), {"citra_graphics_api", "Vulkan"});
        session = std::make_unique<Session>(std::move(*game), data, coresFolder, launch.choices, extraOptions,
                                            play.filterFor(*system), play.autoSave, launch.fromStart, vsync ? refreshRate : 0, [this, &withVulkan, &window, automatic] {
            const auto& wanted = ::Environment::getInstance();
            withVulkan = engine().drawsWithVulkan();
            if (withVulkan) {
                graphicsVendor = vulkanHere->name;
                if (automatic) vulkanStarts.begin();
                // Two can't draw on a window.
                if (wanted.isUseVulkan()) vulkan.reset();
                else engine().useGraphics(vulkanGraphics(window));
            }
            // Also for the cores that can't draw with Vulkan.
            else useScreen(WantedOpenGl {wanted.wantsCoreProfile(), wanted.wantedGLVersion(), !uncapped});
            return std::pair(width, height);
        });
        if (ui) ui->setInGame(true);
        const auto& opened = session->game();
        previews = QString::fromStdString(data.previews(opened.core->coreName) + '/' + opened.fileName);
        session->autoSaved = [this] { savePreview(Session::AUTOSAVE); };
        // Their pictures go with them.
        session->autoSaveKept = [this](int keep) {
            for (int i = keep; i > 0; i--) {
                const auto to = previewFile(previews, Session::earlierAutoSave(i));
                QFile::remove(to);
                QFile::rename(previewFile(previews, i > 1 ? Session::earlierAutoSave(i - 1) : Session::AUTOSAVE), to);
            }
        };
        const auto remaps = readRemaps(session->game(), data);
        controls->setGame(session->game().system, session->game().config, remaps, launch.turbo);
        touchControls->resize(width, height, density);
        touchControls->setGame(&session->game(), remaps, launch.touched);
        applyControllers();
        path = QString::fromStdString(launch.path);
        launched = launch;
        crashNews.clear();
        paused = fastForward = fastHeld = runOnce = false;
        if (!launch.again) {
            cheats.clear();
            pausedByUser = fastLocked = false;
        }
        engine().setImmersiveMode(play.immersive);
        engine().setMaxFps(play.maxFps, play.fastForwardFps());
        applySound();
        applyRumble();
        fpsLine.clear();
        if (play.fps == PlaySettings::Fps::Detailed) stats.start(graphicsVendor);
        message = keysHint = {};
        framesTimed = framesRun = 0;
        playingSince = steady_clock::now();
        keepScreenOn(true, surface->winId());
        if (!launch.again) {
            emit started(QString::fromStdString(launch.path), QString::fromStdString(session->game().system->id), QString::fromStdString(session->game().title()),
                         controls->usesKeyboard(), session->game().system->fastForwardSupport);
        }
        if (!cheats.empty()) sendCheats();
        tellDisks();
        updatePause();
        updateFastForward();
        if (const auto& patch = session->game().unusablePatch; !patch.empty() && !launch.again) {
            show({"warning", text("game_toast_patch_unusable").replace("%1$s", QString::fromStdString(patch)).toStdString(), true});
        }
    } catch (const std::exception& problem) {
        logLine(std::string("Error: ") + problem.what());
        vulkanStarts.worked();
        if (withVulkan && !session && automatic) {
            auto withOpenGl = launch;
            withOpenGl.graphicsApi = GraphicsApi::OpenGL;
            withOpenGl.system = chosen;
            doOpen(withOpenGl);
            // It wasn't the game: the next ones don't try it either, until the app closes.
            if (session && vulkanHere) vulkanHere->good = false;
            return;
        }
        emit failed(QString::fromUtf8(problem.what()) + (withVulkan ? "\n\n" + tl("Choosing OpenGL in Settings, Video and sound may help.") : QString()));
        // It says that it stopped.
        if (session) return doClose();
        if (context) {
            context->doneCurrent();
            context.reset();
        }
        emit stopped(std::chrono::duration_cast<std::chrono::seconds>(played).count());
    }
}

std::shared_ptr<const libretrodroid::VulkanWindow> Player::vulkanScreen(GraphicsApi api, const std::string& card) {
    // Only looked at here, when something starts: a charger that comes or goes doesn't change a running game's card.
    auto now = cardChoice(card);
    const bool another = chosenCard != now;
    chosenCard = std::move(now);
    if (another) vulkanHere.reset();
    if (another || api == GraphicsApi::OpenGL) vulkan.reset();
    const bool automatic = api == GraphicsApi::Automatic;
    const auto fits = [&] { return !vulkanHere->name.empty() && (!automatic || vulkanHere->good); };
    if (api == GraphicsApi::OpenGL || (vulkanHere && !fits()) || (automatic && !vulkanStarts.begin())) return nullptr;
    useScreen({});
    auto window = vulkanWindow(surface->winId(), vsync, chosenCard);
    if (!vulkanHere) vulkanHere = vulkanCard(*window);
    // What draws with it begins it again.
    if (automatic) vulkanStarts.cancel();
    return fits() ? window : nullptr;
}

std::shared_ptr<libretrodroid::VulkanGraphics> Player::vulkanGraphics(std::shared_ptr<const libretrodroid::VulkanWindow> window) {
    const auto id = surface->winId();
    if (vulkan && !vulkan->isBroken() && vulkanOn == id && vulkanFor == chosenCard) {
        vulkan->setVsync(window->vsync);
        return vulkan;
    }
    // Before the new one: two can't draw on a window.
    vulkan.reset();
    // It uses the window's as long as it's there.
    struct Both {
        explicit Both(std::shared_ptr<const libretrodroid::VulkanWindow> on) : window(std::move(on)), graphics(window.get(), nullptr, false) {}
        const std::shared_ptr<const libretrodroid::VulkanWindow> window;
        libretrodroid::VulkanGraphics graphics;
    };
    vulkanOn = id;
    vulkanFor = chosenCard;
    const auto both = std::make_shared<Both>(std::move(window));
    vulkan = std::shared_ptr<libretrodroid::VulkanGraphics>(both, &both->graphics);
    return vulkan;
}

void Player::useScreen(const std::optional<WantedOpenGl>& openGl) {
    const auto screen = getScreen(openGl);
    surface = screen.window;
    width = screen.width;
    height = screen.height;
    density = screen.density;
    if (!openGl) return;
    context.reset(screen.context);
    if (!context) throw std::runtime_error(tls("This computer's graphics driver doesn't offer OpenGL 3.\nUpdating the driver may help."));
    if (!context->makeCurrent(surface)) throw std::runtime_error("OpenGL doesn't start.");
    libretrodroid::desktopgl::load();
    auto text = [](GLenum name) {
        const auto* value = reinterpret_cast<const char*>(glGetString(name));
        return std::string(value != nullptr ? value : "?");
    };
    graphicsVendor = text(GL_VENDOR);
    logLine("Graphics: " + text(GL_RENDERER) + ", OpenGL " + text(GL_VERSION));
    frameQueue.start(*context);
    graphicsReset = nullptr;
    if (context->format().testOption(QSurfaceFormat::ResetNotification)) {
        for (const char* name : {"glGetGraphicsResetStatus", "glGetGraphicsResetStatusARB"}) {
            if (graphicsReset == nullptr) graphicsReset = reinterpret_cast<decltype(graphicsReset)>(context->getProcAddress(name));
        }
    }
}

bool Player::graphicsCrashed() const {
    return context ? graphicsReset != nullptr && graphicsReset() != GL_NO_ERROR : graphics().isBroken();
}

void Player::recoverGraphics() {
    logLine("The graphics card's driver crashed");
    vulkan.reset();
    // As PCSX2: something that crashes it every time would never end.
    bool recovered = false;
    const auto now = steady_clock::now();
    const bool again = lastCrash && now - *lastCrash < std::chrono::seconds(15);
    lastCrash = now;
    const bool toOpenGl = again && !context && launched.graphicsApi == GraphicsApi::Automatic;
    if (toOpenGl) vulkanStarts.failed();
    if (toOpenGl || (!again && ::Environment::getInstance().isUseVulkan())) {
        // These cores (PPSSPP, Azahar) can't start their Vulkan again: the game is opened again where it was. Its
        // state isn't in the graphics card.
        const auto choice = std::exchange(play.autoSave.onExit, true);
        session->autoSaved = nullptr;
        session->setAutoSave(play.autoSave);
        unload();
        // Windows takes a few seconds to start the driver again.
        const auto window = vulkanWindow(surface->winId(), vsync, chosenCard);
        if (!toOpenGl) vulkanHere = vulkanCard(*window);
        for (int tries = 0; !toOpenGl && tries < CRASH_TRIES && vulkanHere->name.empty(); tries++) {
            QThread::msleep(CRASH_WAIT);
            vulkanHere = vulkanCard(*window);
        }
        if (!toOpenGl && vulkanHere->name.empty()) {
            // The next game asks again.
            vulkanHere.reset();
            play.autoSave.onExit = choice;
            emit failed(tl(GRAPHICS_LOST));
            emit stopped(std::chrono::duration_cast<std::chrono::seconds>(played).count());
            return;
        }
        auto launch = launched;
        launch.fromStart = false;
        launch.again = true;
        doOpen(launch);
        play.autoSave.onExit = choice;
        if (!session) return;
        session->setAutoSave(play.autoSave);
        crashNews = tls("The graphics card's driver crashed, and the game was opened again");
        return show({"warning", crashNews, true});
    }
    if (!again) {
        forgetTexts();
        for (int tries = 0; tries <= CRASH_TRIES && !recovered; tries++) {
            if (tries > 0) QThread::msleep(CRASH_WAIT);
            try {
                const auto& wanted = ::Environment::getInstance();
                engine().remakeGraphics([&] {
                    if (context) useScreen(WantedOpenGl {wanted.wantsCoreProfile(), wanted.wantedGLVersion(), !uncapped});
                    else engine().useGraphics(vulkanGraphics(vulkanWindow(surface->winId(), vsync, chosenCard)));
                });
                recovered = true;
            } catch (const std::exception& problem) {
                logLine(std::string("Not back yet: ") + problem.what());
            }
        }
    }
    if (!recovered) {
        session->closeWithoutState();
        emit failed(tl(GRAPHICS_LOST));
        return doClose();
    }
    engine().onSurfaceChanged(unsigned(width), unsigned(height));
    framesTimed = 0;
    // The picture went with the driver: a paused game needs another one.
    if (paused) runOnce = redraw = true;
    show({"warning", tls("The graphics card's driver crashed, but the game goes on"), true});
}

void Player::forgetTexts() {
    for (auto* overlay : {&messageText, &hintText, &centerText, &speedText, &mutedText, &fpsOverlay, &shade}) overlay->forget();
    touchControls->forget();
    if (ui) ui->forgetGraphics();
}

void Player::doClose() {
    if (!session) return;
    unload();
    emit stopped(std::chrono::duration_cast<std::chrono::seconds>(played).count());
}

void Player::unload() {
    if (!paused) played += steady_clock::now() - playingSince;
    controls->releaseAll();
    keepScreenOn(false, surface->winId());
    launched.touched = touchControls->shown();
    firstController = nullptr;
    touchControls->setGame(nullptr);
    lookAtTouch();
    forgetTexts();
    session.reset();
    vulkanStarts.worked();
    if (uiOnlyMenu) ui.reset();
    if (ui) ui->setInGame(false);
    controls->setGame(nullptr, nullptr);
    stats.stop();
    message = keysHint = {};
    if (context) context->doneCurrent();
    context.reset();
}

void Player::updatePause() {
    // Tests run whether or not their window is in front.
    const bool pause = session && (pausedByUser || (inBackground && !frameLimit) || bigScreenShown());
    if (pause == paused || !session) return;
    paused = pause;
    keepScreenOn(!paused, surface->winId());
    redraw = true;
    touchControls->releaseAll();
    controls->releaseAll();
    if (paused) {
        played += steady_clock::now() - playingSince;
        fastHeld = false;
        updateFastForward();
        session->pause();
    } else {
        playingSince = steady_clock::now();
        session->resume();
        framesTimed = 0;
        updateFastForward();
    }
}

/** The arcade cores say which ones the game has, some of them in its first frame. */
void Player::lookAtArcadeButtons() {
    if (!isArcade(keySetOf(session->game().system->id))) return;
    const auto& core = ::Environment::getInstance();
    if (core.hasPunchesAndKicks()) controls->usePunchesAndKicks();
    const auto buttons = core.getJoypadButtons();
    session->setSixButtons(lemuroid::input::arcadeSixButtons({buttons.begin(), buttons.end()}));
    applyControllers();
}

void Player::drawFrame() {
    // Paused: the same picture again (another size or filter, a message), without the game moving on.
    if (paused && !runOnce && framesRun > 0) {
        engine().redraw();
    } else {
        runOnce = false;
        touchControls->update(steady_clock::now());
        controls->send();
        session->step();
        if (framesRun++ == 0) lookAtArcadeButtons();
    }
    lookAtTouch();
    if (const auto buttons = controls->turboChanged()) {
        launched.turbo = *buttons;
        emit turboChanged(path, QString::fromStdString(*buttons));
    }
    for (auto news : {controls->takeMessage(), session->takeMessage()}) {
        if (news.text.empty()) continue;
        if (!crashNews.empty()) news.text = std::exchange(crashNews, {}) + ".\n" + news.text;
        show(std::move(news));
    }
    engine().handleRumbleUpdates([this](int player, float weak, float strong) { controls->rumble(player, weak * play.rumble, strong * play.rumble); });
    drawTexts();
    present();
}

void Player::drawTexts() {
    auto& graphics = *engine().getGraphics();
    const libretrodroid::CoreStateGuard guard(graphics);
    const auto now = steady_clock::now();
    message.ends(now);
    keysHint.ends(now);
    touchControls->draw(graphics, fastLocked);
    const bool menu = bigScreenShown();
    if (paused && !menu && !lit) {
        shade.darken(graphics, 0.7f, width, height);
        centerText.draw(graphics, {"pause", tls("Paused")}, Overlay::Place::Center, width, height);
    }
    // Paused, they're only drawn once.
    const auto opacity = [this, now](const Timed& each) { return paused ? 1 : each.opacity(now); };
    // Not over the touch controls.
    const auto side = touchControls->shown() ? Overlay::Place::Bottom : Overlay::Place::BottomLeft;
    // The menu has its own.
    if (!menu) {
        const int above = messageText.draw(graphics, message.notice, side, width, height, opacity(message));
        hintText.draw(graphics, keysHint.notice, side, width, height, opacity(keysHint), above);
    }
    if (menu && ui->coversGame()) return ui->draw(graphics, unsigned(width), unsigned(height), density);
    // For as long as they're on, one under another in the corner that the FPS don't use.
    const auto corner = play.fpsOnRight ? Overlay::Place::TopLeft : Overlay::Place::TopRight;
    int below = 0;
    if ((fastHeld || fastLocked) && session->game().system->fastForwardSupport) {
        below = speedText.draw(graphics, {"fast", "x" + std::to_string(play.fastForwardSpeed)}, corner, width, height);
    }
    if (play.muted) mutedText.draw(graphics, {"mute", tls("Sound off")}, corner, width, height, 1, below);
    if (play.fps != PlaySettings::Fps::Off) fpsOverlay.draw(graphics, {{}, fpsLine}, play.fpsOnRight ? Overlay::Place::TopRight : Overlay::Place::TopLeft, width, height);
    if (menu) ui->draw(graphics, unsigned(width), unsigned(height), density);
}

libretrodroid::Graphics& Player::graphics() const { return uiGraphics ? *uiGraphics : *engine().getGraphics(); }

// The full-screen UI, with no game

bool Player::startBigScreenGraphics() {
    vsync = QSurfaceFormat::defaultFormat().swapInterval() > 0;
    refreshRate = uiWith.refreshRate;
    uiNew = true;
    const auto starting = steady_clock::now();
    const auto done = [&starting] {
        logLine("The full-screen UI's graphics took " + sinceText(starting));
        return true;
    };
    try {
        const auto window = vulkanScreen(uiWith.api, uiWith.card);
        if (window && uiWith.api == GraphicsApi::Automatic) vulkanStarts.begin();
        if (window) uiGraphics = vulkanGraphics(window);
    } catch (const std::exception& problem) {
        logLine(std::string("No Vulkan for the full-screen UI: ") + problem.what());
    }
    uiWithVulkan = uiGraphics != nullptr;
    if (uiGraphics) return done();
    try {
        useScreen(WantedOpenGl {});
        uiGraphics = std::make_unique<libretrodroid::GlGraphics>(3);
    } catch (const std::exception& problem) {
        logLine(std::string("No full-screen UI: ") + problem.what());
        context.reset();
        return false;
    }
    return done();
}

void Player::dropBigScreenGraphics() {
    if (ui) ui->forgetGraphics();
    if (!uiGraphics) return;
    uiGraphics.reset();
    if (leaving) vulkan.reset();
    vulkanStarts.worked();
    if (context) context->doneCurrent();
    context.reset();
}

void Player::runBigScreen() {
    if (!uiGraphics && !startBigScreenGraphics()) {
        ui.reset();
        emit bigScreenReady(false);
        return;
    }
    updateStatus();
    if (!redraw && !ui->needsDraw() && !frameLimit) return;
    redraw = false;
    uiGraphics->setScreenSize(unsigned(width), unsigned(height));
    uiGraphics->clearScreen();
    ui->draw(*uiGraphics, unsigned(width), unsigned(height), density);
    if (frameLimit && ++framesRun >= *frameLimit) {
        if (!screenshot.empty()) saveScreen();
        frameLimit.reset();
        emit stopped(0);
    }
    if (graphicsCrashed()) return recoverBigScreen();
    present();
    if (std::exchange(uiNew, false)) emit bigScreenReady(true);
}

void Player::recoverBigScreen() {
    logLine("The graphics card's driver crashed");
    const auto now = steady_clock::now();
    const bool again = lastCrash && now - *lastCrash < std::chrono::seconds(15);
    lastCrash = now;
    const bool toOpenGl = again && uiWithVulkan && uiWith.api == GraphicsApi::Automatic;
    uiGraphics->contextLost();
    dropBigScreenGraphics();
    vulkan.reset();
    if (toOpenGl) {
        vulkanStarts.failed();
        if (startBigScreenGraphics()) return;
    }
    for (int tries = 0; !again && tries <= CRASH_TRIES; tries++) {
        // Windows takes a few seconds to start the driver again.
        QThread::msleep(CRASH_WAIT);
        vulkanHere.reset();
        if (startBigScreenGraphics()) return;
    }
    ui.reset();
    emit bigScreenReady(false);
}

void Player::updateStatus() {
    const auto now = steady_clock::now();
    if (now - clockTime < std::chrono::seconds(1)) return;
    clockTime = now;
    if (batteryTime == steady_clock::time_point {} || now - batteryTime > std::chrono::seconds(20)) {
        batteryTime = now;
        int percent = -1;
        const auto state = SDL_GetPowerInfo(nullptr, &percent);
        battery = state == SDL_POWERSTATE_ON_BATTERY || state == SDL_POWERSTATE_CHARGING || state == SDL_POWERSTATE_CHARGED ? percent : -1;
    }
    ui->setStatus(QLocale().toString(QTime::currentTime(), QLocale::ShortFormat).toStdString(), battery);
}

void Player::present() {
    const bool exposed = surface->isExposed();
    // Not on the screen (minimized, or not there yet): nothing to show, and no screen to wait for.
    if (exposed) {
        if (context) {
            context->swapBuffers(surface);
            if (vsync) frameQueue.shown();
        } else graphics().present();
    }
    // Nor does the screen set the pace of a paused game's menu with no vertical sync, or the game.
    if (exposed ? !vsync && (paused || !session) : vsync) {
        const auto due = lastPresent + std::chrono::duration_cast<steady_clock::duration>(std::chrono::duration<double>(1 / (refreshRate > 0 ? refreshRate : 60)));
        if (const auto left = due - steady_clock::now(); left.count() > 0) {
            SDL_DelayPrecise(Uint64(std::chrono::duration_cast<std::chrono::nanoseconds>(left).count()));
        }
    }
    const auto now = lastPresent = steady_clock::now();
    if (vulkanStarts.since() && now - *vulkanStarts.since() > std::chrono::seconds(5)) vulkanStarts.worked();
    if (paused || !session) return;

    uint32_t emulated = 0, pictures = 0;
    double gameFps = 0;
    engine().getFrameCounters(&emulated, &pictures, &gameFps);
    if (framesTimed == 0) {
        timingStart = now;
        emulatedBefore = emulated;
        picturesBefore = pictures;
    } else if (const std::chrono::duration<double> spent = now - timingStart; spent.count() >= 1) {
        const double rate = framesTimed / spent.count();
        if (play.fps != PlaySettings::Fps::Off) fpsLine = fpsText(spent.count(), emulated - emulatedBefore, pictures - picturesBefore, gameFps);
        // Vertical sync turned off in the driver's settings, or not working: the clock sets the pace.
        if (vsync && !fastForward && rate > refreshRate * 1.1) {
            logLine("The screen doesn't set the pace (" + std::to_string(rate) + " frames per second)");
            vsync = false;
            engine().setScreenRefreshRate(0);
        }
        framesTimed = 0;
        return;
    }
    framesTimed++;
}

/** As on Android: new pictures a second and the game's speed; and how busy the computer is. */
std::string Player::fpsText(double seconds, uint32_t emulated, uint32_t pictures, double gameFps) {
    constexpr const char *WHITE = "#f0f0f0", *GREEN = "#30d158", *YELLOW = "#ffd60a", *ORANGE = "#ff9f0a", *RED = "#ff453a", *DIM = "#a0a0a4";
    const auto colored = [](const std::string& text, const char* color) { return "<span style=\"color:" + std::string(color) + "\">" + text + "</span>"; };
    const auto fps = std::lround(pictures / seconds);
    const auto speed = gameFps > 0 ? std::lround(emulated / seconds / gameFps * 100) : 0;
    const auto* speedColor = speed >= 95 ? GREEN : speed >= 80 ? YELLOW : RED;
    const auto fpsNumber = colored(std::to_string(fps), speedColor), speedNumber = colored(std::to_string(speed), speedColor) + colored("%", DIM);
    if (play.fps == PlaySettings::Fps::Simple) return fpsNumber + colored(" FPS&nbsp;&nbsp;", DIM) + speedNumber;

    const auto load = stats.latest();
    const auto number = [&](const std::optional<float>& value, const char* unit, float high, float tooHigh) {
        if (!value) return std::string();
        return colored(std::to_string(std::lround(*value)), *value < high ? WHITE : *value < tooHigh ? YELLOW : RED) + colored(unit, DIM);
    };
    const auto degrees = [&](const std::optional<float>& value, float warm, float hot, float tooHot) {
        if (!value) return std::string();
        return colored(std::to_string(std::lround(*value)) + "\u00b0C", *value < warm ? GREEN : *value < hot ? YELLOW : *value < tooHot ? ORANGE : RED);
    };
    // As on Android: the names on the left, the values on the right.
    std::string table = "<table cellspacing=\"0\" cellpadding=\"0\">";
    const auto row = [&](const char* name, const std::string& first, const std::string& second = {}) {
        if (first.empty() && second.empty()) return;
        const auto* space = first.empty() || second.empty() ? "" : "&nbsp;&nbsp;&nbsp;";
        table += "<tr><td>" + colored(name, DIM) + "&nbsp;&nbsp;&nbsp;</td><td align=\"right\">" + first + space + second + "</td></tr>";
    };
    row("FPS", fpsNumber);
    row(tls("Speed").c_str(), speedNumber);
    row("CPU", number(load.cpu, "%", 75, 90), degrees(load.cpuTemperature, 70, 85, 95));
    row("GPU", number(load.gpu, "%", 75, 90), degrees(load.gpuTemperature, 65, 80, 90));
    if (load.appMemory || load.allMemory) row("RAM", "&nbsp;");
    row(("&nbsp;&nbsp;" + tls("App")).c_str(), number(load.appMemory, "%", 75, 90));
    row(("&nbsp;&nbsp;" + tls("Device")).c_str(), number(load.allMemory, "%", 75, 90));
    return table + "</table>";
}

QImage Player::picture() {
    engine().redraw();
    const auto bounds = engine().getPictureBounds();
    const auto across = [](float place, int size) { return std::clamp(int(std::lround((place + 1) / 2 * float(size))), 0, size); };
    const int left = std::min(across(bounds.left, width), width - 1), right = std::max(across(bounds.right, width), left + 1);
    const int top = std::min(across(bounds.top, height), height - 1), bottom = std::max(across(bounds.bottom, height), top + 1);
    QImage image(right - left, bottom - top, QImage::Format_RGBA8888);
    {
        auto& graphics = *engine().getGraphics();
        const libretrodroid::CoreStateGuard guard(graphics);
        graphics.readScreen({left, height - bottom, unsigned(right - left), unsigned(bottom - top)}, image.bits());
    }
    // What was just drawn isn't what's on the screen when paused.
    redraw = true;
    return image.convertToFormat(QImage::Format_RGB32);
}

QString previewFile(const QString& game, int slot) {
    // As on Android: 0 is the autosave.
    const int before = Session::sessionsBefore(slot);
    return before > 0 ? QString("%1.slot0.bak%2.jpg").arg(game).arg(before) : QString("%1.slot%2.jpg").arg(game).arg(slot + 1);
}

void Player::savePreview(int slot) {
    writers.start([image = picture(), file = previewFile(previews, slot)] {
        const bool large = std::max(image.width(), image.height()) > PREVIEW_SIZE;
        QSaveFile output(file);
        if (output.open(QIODevice::WriteOnly) &&
            (large ? image.scaled(PREVIEW_SIZE, PREVIEW_SIZE, Qt::KeepAspectRatio, Qt::SmoothTransformation) : image).save(&output, "JPG", 80)) output.commit();
    });
}

void Player::takeScreenshot() {
    session->step();
    drawTexts();
    saveScreen();
}

void Player::saveScreen() {
    QImage picture(width, height, QImage::Format_RGBA8888);
    graphics().readScreen({0, 0, unsigned(width), unsigned(height)}, picture.bits());
    if (!picture.convertToFormat(QImage::Format_RGB32).save(QString::fromStdString(screenshot))) {
        logLine("The screenshot couldn't be written");
    }
}

} // namespace app
