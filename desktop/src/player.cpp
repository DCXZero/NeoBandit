// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "player.h"

#include <QImage>
#include <QOpenGLContext>
#include <QSemaphore>
#include <QWindow>

#include <cmath>
#include <memory>
#include <stdexcept>

#include "gl.h"
#include "libretrodroid.h"
#include "platform_sdl.h"
#include "remapfile.h"

using libretrodroid::LibretroDroid;
using std::chrono::steady_clock;

namespace app {

namespace {

constexpr unsigned FAST_FORWARD_SPEED = 4;

LibretroDroid& engine() { return LibretroDroid::getInstance(); }

} // namespace

Player::Player(const DataFolder& data, std::string coresFolder, QWindow* surface, AskSystem ask, NewContext newContext)
        : data(data), coresFolder(std::move(coresFolder)), surface(surface), ask(std::move(ask)),
          newContext(std::move(newContext)) {
    setObjectName("Game");
    start(QThread::HighPriority);
}

Player::~Player() {
    post([this] { quit = true; });
    wait();
}

// The window's side

void Player::post(std::function<void()> command) {
    QMutexLocker guard(&lock);
    commands.push_back(std::move(command));
    wake.wakeOne();
}

void Player::open(Launch launch) {
    if (launch.context != nullptr) launch.context->moveToThread(this);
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
    post([this, event] { if (session && !paused) controls->handle(event); });
}

void Player::setControls(ControlsConfig config) {
    post([this, config = std::move(config)] { controls->setConfig(config); });
}

void Player::listenTo(const std::string& gamepadId) {
    post([this, gamepadId] {
        // What was pressed until now isn't the answer.
        SDL_FlushEvents(SDL_EVENT_GAMEPAD_AXIS_MOTION, SDL_EVENT_GAMEPAD_BUTTON_UP);
        controls->listen(gamepadId);
        listening = !gamepadId.empty();
    });
}

void Player::setPaused(bool pause) {
    post([this, pause] { pausedByUser = pause; updatePause(); });
}

void Player::setInBackground(bool background) {
    post([this, background] { inBackground = background; updatePause(); });
}

void Player::setFastForward(bool fast) {
    post([this, fast] {
        if (!session || paused || fast == fastForward || !session->game().system->fastForwardSupport) return;
        fastForward = fast;
        framesTimed = 0;
        engine().setFrameSpeed(fast ? FAST_FORWARD_SPEED : 1);
    });
}

void Player::setFilter(const VideoFilter& filter) {
    post([this, filter] {
        if (!session) return;
        session->setFilter(filter);
        redraw = true;
    });
}

void Player::setVolume(float volume) {
    post([volume] { engine().setAudioVolume(volume); });
}

void Player::setShowFps(bool show) {
    post([this, show] { showFps = show; redraw = true; });
}

void Player::setOption(const std::string& coreId, const lemuroid::catalog::CoreVariable& option) {
    post([this, coreId, option] {
        if (!session || session->game().core->id != coreId) return;
        const auto key = lemuroid::coreoptions::resolveKey(option.key, session->game().fileName);
        engine().updateVariable({key, option.value, ""});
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
        const auto name = std::to_string(slot + 1);
        const bool saved = session->saveState(slot);
        message = saved ? "Saved state " + name : "State not saved";
        messageEnd = steady_clock::now() + std::chrono::seconds(3);
        redraw = true;
    });
}

void Player::loadState(int slot) {
    post([this, slot] {
        if (!session) return;
        const auto name = std::to_string(slot + 1);
        const bool loaded = session->loadState(slot);
        // Some cores forget them.
        if (loaded && !cheats.empty()) sendCheats();
        runOnce = loaded;
        message = loaded ? "Loaded state " + name : "No state " + name + " that can be loaded";
        messageEnd = steady_clock::now() + std::chrono::seconds(3);
        redraw = true;
    });
}

void Player::nextDisk() {
    post([this] {
        if (!session) return;
        const auto disk = session->nextDisk();
        message = disk ? "Disc " + std::to_string(*disk) : "This game has a single disc";
        messageEnd = steady_clock::now() + std::chrono::seconds(3);
        redraw = true;
    });
}

void Player::reset() {
    post([this] {
        if (!session) return;
        engine().reset();
        if (!cheats.empty()) sendCheats();
        runOnce = true;
    });
    tell("Reset");
}

void Player::tell(const std::string& text, bool hint) {
    post([this, text, hint] {
        if (hint && !message.empty()) return;
        message = text;
        messageEnd = steady_clock::now() + std::chrono::seconds(3);
        redraw = true;
    });
}

void Player::resize(int newWidth, int newHeight) {
    if (newWidth <= 0 || newHeight <= 0) return;
    post([this, newWidth, newHeight] {
        width = newWidth;
        height = newHeight;
        if (session) engine().onSurfaceChanged(unsigned(width), unsigned(height));
        redraw = true;
    });
}

void Player::drawAgain() {
    post([this] { redraw = true; });
}

void Player::setRefreshRate(float rate) {
    post([this, rate] {
        if (rate <= 0 || std::abs(rate - refreshRate) < 0.01f) return;
        refreshRate = rate;
        framesTimed = 0;
        if (session && vsync) engine().setScreenRefreshRate(rate);
    });
}

void Player::stopAfter(unsigned frames, const std::string& picture) {
    post([this, frames, picture] { frameLimit = frames; screenshot = picture; });
}

// The game's side

void Player::run() {
    // About 10 ms of sound at a time.
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
    // SDL would keep the app from ending when the system asks it to.
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    // Gamepads work with no SDL window, and come and go from a thread that isn't the main one.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
    if (!SDL_Init(SDL_INIT_GAMEPAD)) logLine(std::string("No gamepads: ") + SDL_GetError());
    // Without sound the game still plays.
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) logLine(std::string("No sound: ") + SDL_GetError());
    controls = std::make_unique<Controls>();

    while (!quit) {
        const bool idle = !session || (paused && !redraw && message.empty());
        // Wakes now and then for gamepads that come and go; often when a button of theirs can do something.
        runCommands(!idle ? 0 : listening ? 10 : session && !inBackground ? 30 : 1000);
        if (quit) break;
        handleGamepads();
        if (!session) continue;
        if (!paused || redraw) {
            redraw = false;
            drawFrame();
        } else {
            // Paused with a message to take away later.
            if (steady_clock::now() > messageEnd) {
                message.clear();
                redraw = true;
            }
            QThread::msleep(50);
        }
        if (session && frameLimit && framesRun >= *frameLimit) {
            if (!screenshot.empty()) takeScreenshot();
            doClose();
        }
    }
    doClose();
    controls.reset();
    SDL_Quit();
}

void Player::handleGamepads() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_GAMEPAD_ADDED || event.type == SDL_EVENT_GAMEPAD_REMOVED) {
            controls->handle(event);
            emit gamepadsChanged(controls->gamepads());
        } else if (listening) {
            if (const auto code = controls->pressed(event)) {
                listening = false;
                emit gamepadPressed(*code);
            }
        } else if (session) {
            // Pause also works while paused, but not with another window in front.
            if (const auto known = controls->shortcut(event); known && !(paused && inBackground)) emit shortcut(known->first, known->second);
            else if (!paused) controls->handle(event);
        }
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
    // Whatever happens, it ends here.
    std::unique_ptr<QOpenGLContext> own(launch.context);
    width = launch.width;
    height = launch.height;
    try {
        auto game = openGameFile(launch.path, data, ask, launch.system);
        if (!game) {
            emit stopped(0);
            return;
        }
        if (!own || !own->makeCurrent(surface)) throw std::runtime_error("The game's picture can't be drawn: OpenGL doesn't start.");
        if (launch.prepare) launch.prepare(*game);
        context = std::move(own);
        useContext();
        vsync = context->format().swapInterval() > 0;
        refreshRate = launch.refreshRate;
        logLine("Screen: " + std::to_string(refreshRate) + " Hz, vsync " + (vsync ? "on" : "off"));

        session = std::make_unique<Session>(std::move(*game), data, coresFolder, launch.choices, launch.extraOptions,
                                            launch.filter, vsync ? refreshRate : 0, width, height,
                                            [this](bool coreProfile, std::pair<unsigned, unsigned> version) {
            if (!coreProfile) return;
            // Some cores only draw right in the kind they ask for. Without it, the first is the best there is.
            std::unique_ptr<QOpenGLContext> better(newContext(version));
            if (!better) return logLine("This driver has no core OpenGL context");
            context->doneCurrent();
            if (!better->makeCurrent(surface)) {
                logLine("The core OpenGL context doesn't start");
                context->makeCurrent(surface);
                return;
            }
            context = std::move(better);
            useContext();
        });
        engine().setAudioVolume(launch.volume);
        controls->setGame(session->game().system, session->game().config, readRemaps(session->game(), data));
        cheats.clear();
        pausedByUser = paused = fastForward = runOnce = false;
        message.clear();
        framesTimed = framesRun = 0;
        played = {};
        playingSince = steady_clock::now();
        keepScreenOn(true, surface->winId());
        emit started(QString::fromStdString(launch.path), QString::fromStdString(session->game().system->id), QString::fromStdString(session->game().title()),
                     controls->usesKeyboard(), session->game().system->fastForwardSupport);
        updatePause();
    } catch (const std::exception& problem) {
        logLine(std::string("Error: ") + problem.what());
        emit failed(QString::fromUtf8(problem.what()));
        // It says that it stopped.
        if (session) return doClose();
        if (context) {
            context->doneCurrent();
            context.reset();
        }
        emit stopped(0);
    }
}

/** The functions and the log line of a context that was just made current. */
void Player::useContext() {
    libretrodroid::desktopgl::load();
    auto text = [](GLenum name) {
        const auto* value = reinterpret_cast<const char*>(glGetString(name));
        return std::string(value != nullptr ? value : "?");
    };
    logLine("Graphics: " + text(GL_RENDERER) + ", OpenGL " + text(GL_VERSION));
}

void Player::doClose() {
    if (!session) return;
    if (!paused) played += steady_clock::now() - playingSince;
    controls->releaseAll();
    keepScreenOn(false, surface->winId());
    session.reset();
    controls->setGame(nullptr, nullptr);
    for (auto* overlay : {&messageText, &centerText, &fpsText}) overlay->forget();
    message.clear();
    context->doneCurrent();
    context.reset();
    emit stopped(std::chrono::duration_cast<std::chrono::seconds>(played).count());
}

void Player::updatePause() {
    // Tests run whether or not their window is in front.
    const bool pause = session && (pausedByUser || (inBackground && !frameLimit));
    if (pause == paused || !session) return;
    paused = pause;
    keepScreenOn(!paused, surface->winId());
    redraw = true;
    controls->releaseAll();
    if (paused) {
        played += steady_clock::now() - playingSince;
        if (fastForward) engine().setFrameSpeed(1);
        fastForward = false;
        session->pause();
    } else {
        playingSince = steady_clock::now();
        session->resume();
        framesTimed = 0;
    }
}

void Player::drawFrame() {
    // Paused: the same picture again (another size or filter, a message), without the game moving on.
    if (paused && !runOnce && framesRun > 0) {
        engine().redraw();
    } else {
        runOnce = false;
        controls->send();
        session->step();
        framesRun++;
    }
    if (auto news = session->takeMessage(); !news.empty()) {
        message = std::move(news);
        messageEnd = steady_clock::now() + std::chrono::seconds(3);
    }
    engine().handleRumbleUpdates([this](int player, float weak, float strong) { controls->rumble(player, weak, strong); });
    drawTexts();
    present();
}

void Player::drawTexts() {
    if (!message.empty() && steady_clock::now() > messageEnd) message.clear();
    if (paused) centerText.draw("Paused", Overlay::Place::Center, width, height);
    if (!message.empty()) messageText.draw(message, Overlay::Place::Bottom, width, height);
    else if (showFps) fpsText.draw(fpsLine, Overlay::Place::Bottom, width, height);
}

void Player::present() {
    // Not on the screen (minimized, or not there yet): nothing to show, and no screen to wait for.
    if (surface->isExposed()) {
        context->swapBuffers(surface);
    } else if (vsync) {
        const auto due = lastPresent + std::chrono::duration_cast<steady_clock::duration>(std::chrono::duration<double>(1 / refreshRate));
        if (const auto left = due - steady_clock::now(); left.count() > 0) {
            SDL_DelayPrecise(Uint64(std::chrono::duration_cast<std::chrono::nanoseconds>(left).count()));
        }
    }
    const auto now = lastPresent = steady_clock::now();
    if (paused) return;

    uint32_t emulated = 0, pictures = 0;
    double gameFps = 0;
    engine().getFrameCounters(&emulated, &pictures, &gameFps);
    if (framesTimed == 0) {
        timingStart = now;
        emulatedBefore = emulated;
    } else if (const std::chrono::duration<double> spent = now - timingStart; spent.count() >= 1) {
        const double rate = framesTimed / spent.count();
        fpsLine = std::to_string(std::lround((emulated - emulatedBefore) / spent.count())) + " FPS";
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

void Player::takeScreenshot() {
    session->step();
    QImage picture(width, height, QImage::Format_RGBA8888);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, picture.bits());
    if (!picture.flipped(Qt::Vertical).convertToFormat(QImage::Format_RGB32).save(QString::fromStdString(screenshot))) {
        logLine("The screenshot couldn't be written");
    }
}

} // namespace app
