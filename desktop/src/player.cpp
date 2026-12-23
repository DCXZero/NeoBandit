// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "player.h"

#include <QDateTime>
#include <QDir>
#include <QImage>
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
#include "libretrodroid.h"
#include "platform_sdl.h"
#include "remapfile.h"
#include "screenslayout.h"

using libretrodroid::LibretroDroid;
using std::chrono::steady_clock;

namespace app {

namespace {

/** The long side of the states' pictures. */
constexpr int PREVIEW_SIZE = 400;
constexpr std::chrono::seconds MESSAGE_TIME {3}, HINT_TIME {12};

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
    writers.waitForDone();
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
    post([this, config = std::move(config)] { controls->setConfig(config); emit gamepadsChanged(controls->gamepads()); });
}

void Player::listenTo(const std::string& gamepadId) {
    post([this, gamepadId] {
        // What was pressed until now isn't the answer.
        SDL_FlushEvents(SDL_EVENT_GAMEPAD_AXIS_MOTION, SDL_EVENT_GAMEPAD_BUTTON_UP);
        controls->listen(gamepadId);
        listening = !gamepadId.empty();
        listeningToAll = gamepadId == Controls::ANY;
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

void Player::setInBackground(bool background, Light how) {
    post([this, background, how] {
        inBackground = background;
        if (std::exchange(light, how) != how) redraw = true;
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

void Player::setOption(const std::string& coreId, const lemuroid::catalog::CoreVariable& option) {
    post([this, coreId, option] {
        if (!session || session->game().core->id != coreId) return;
        const auto key = lemuroid::coreoptions::resolveKey(option.key, session->game().fileName);
        engine().updateVariable({key, option.value, ""});
        if (key == "melonds_screen_layout1") engine().updateVariable({"melonds_screen_layout2", std::string(otherLayout(option.value)), ""});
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
        if (saved) savePreview(slot);
        show(saved ? Notice {"save", "Saved state " + name} : Notice {"warning", "State not saved", true});
    });
}

void Player::loadState(int slot) {
    post([this, slot] {
        if (!session) return;
        const int before = Session::sessionsBefore(slot);
        const auto name = before > 0 ? "earlier autosave " + std::to_string(before)
                        : slot == Session::AUTOSAVE ? std::string("autosave") : "state " + std::to_string(slot + 1);
        const bool loaded = session->loadState(slot);
        // Some cores forget them.
        if (loaded && !cheats.empty()) sendCheats();
        runOnce = loaded;
        if (loaded) tellDisks();
        show(loaded ? Notice {"load", "Loaded " + name} : Notice {"warning", "No " + name + " that can be loaded", true});
    });
}

void Player::changeDisk(int disk) {
    post([this, disk] {
        if (!session || !session->changeDisk(disk)) return;
        tellDisks();
        show({"disc", "Disc " + std::to_string(disk + 1)});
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
            tell(image.save(folder + '/' + name + ".png") ? Notice {"camera", "Screenshot saved"} : Notice {"warning", "The screenshot couldn't be saved", true});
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
    tell({"reset", "Reset"});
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
    message.show(std::move(notice), MESSAGE_TIME);
    redraw = true;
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
        const bool idle = !session || (paused && !redraw && !message.shown() && !keysHint.shown());
        // Wakes now and then for gamepads that come and go; often when a button of theirs can do something.
        runCommands(!idle ? 0 : listening || !watched.empty() ? 10 : session && !inBackground ? 30 : 1000);
        if (quit) break;
        handleGamepads();
        if (!session) continue;
        if (!paused || redraw) {
            redraw = false;
            drawFrame();
        } else {
            // Paused with a message to take away later.
            const auto now = steady_clock::now();
            const bool ended = message.ends(now), hintEnded = keysHint.ends(now);
            if (ended || hintEnded) redraw = true;
            QThread::msleep(watched.empty() ? 50 : 10);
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
        if (!watched.empty()) if (const auto used = controls->used(event); !used.empty()) emit gamepadUsed(QString::fromStdString(used));
        if (event.type == SDL_EVENT_GAMEPAD_ADDED || event.type == SDL_EVENT_GAMEPAD_REMOVED) {
            controls->handle(event);
            emit gamepadsChanged(controls->gamepads());
        } else if (listening) {
            if (const auto code = controls->pressed(event)) {
                listening = listeningToAll;
                emit gamepadPressed(*code);
            }
        } else if (session && watched.empty()) {
            // Pause also works while paused, but not with another window in front.
            if (const auto known = controls->shortcut(event); known && !(paused && inBackground)) emit shortcut(known->first, known->second);
            else if (!paused) controls->handle(event);
        }
    }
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

        const auto* system = game->system;
        // Asked for while the core loads.
        ::Environment::getInstance().setUsername(game->core->id == "MELONDS" ? launch.dsUsername : std::string());
        session = std::make_unique<Session>(std::move(*game), data, coresFolder, launch.choices, launch.extraOptions,
                                            play.filterFor(*system), play.autoSave, launch.fromStart, vsync ? refreshRate : 0, width, height,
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
        controls->setGame(session->game().system, session->game().config, readRemaps(session->game(), data), launch.turbo);
        path = QString::fromStdString(launch.path);
        cheats.clear();
        pausedByUser = paused = fastForward = fastHeld = fastLocked = runOnce = false;
        engine().setImmersiveMode(play.immersive);
        engine().setMaxFps(play.maxFps, play.fastForwardFps());
        applySound();
        applyRumble();
        fpsLine.clear();
        if (play.fps == PlaySettings::Fps::Detailed) stats.start(graphicsVendor);
        message = keysHint = {};
        framesTimed = framesRun = 0;
        played = {};
        playingSince = steady_clock::now();
        keepScreenOn(true, surface->winId());
        emit started(QString::fromStdString(launch.path), QString::fromStdString(session->game().system->id), QString::fromStdString(session->game().title()),
                     controls->usesKeyboard(), session->game().system->fastForwardSupport);
        tellDisks();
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
    graphicsVendor = text(GL_VENDOR);
    logLine("Graphics: " + text(GL_RENDERER) + ", OpenGL " + text(GL_VERSION));
}

void Player::doClose() {
    if (!session) return;
    if (!paused) played += steady_clock::now() - playingSince;
    controls->releaseAll();
    keepScreenOn(false, surface->winId());
    session.reset();
    controls->setGame(nullptr, nullptr);
    stats.stop();
    for (auto* overlay : {&messageText, &hintText, &centerText, &speedText, &mutedText, &fpsOverlay, &shade}) overlay->forget();
    message = keysHint = {};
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
    if (const auto buttons = controls->turboChanged()) emit turboChanged(path, QString::fromStdString(*buttons));
    if (auto news = controls->takeMessage(); !news.empty()) show({"turbo", std::move(news)});
    if (auto news = session->takeMessage(); !news.empty()) show({"warning", std::move(news), true});
    engine().handleRumbleUpdates([this](int player, float weak, float strong) { controls->rumble(player, weak * play.rumble, strong * play.rumble); });
    drawTexts();
    present();
}

void Player::drawTexts() {
    const auto now = steady_clock::now();
    message.ends(now);
    keysHint.ends(now);
    // Not twice under a window that darkens it too, unless the user paused it: it stays as it was.
    if (light != Light::Lit && (pausedByUser || (paused && light != Light::Covered))) shade.darken(0.7f, width, height);
    if (paused && light != Light::Lit) centerText.draw({"pause", "Paused"}, Overlay::Place::Center, width, height);
    // Paused, they're only drawn once.
    const auto opacity = [this, now](const Timed& each) { return paused ? 1 : each.opacity(now); };
    const int above = messageText.draw(message.notice, Overlay::Place::BottomLeft, width, height, opacity(message));
    hintText.draw(keysHint.notice, Overlay::Place::BottomLeft, width, height, opacity(keysHint), above);
    // For as long as they're on, one under another in the corner that the FPS don't use.
    const auto corner = play.fpsOnRight ? Overlay::Place::TopLeft : Overlay::Place::TopRight;
    int below = 0;
    if ((fastHeld || fastLocked) && session->game().system->fastForwardSupport) {
        below = speedText.draw({"fast", "x" + std::to_string(play.fastForwardSpeed)}, corner, width, height);
    }
    if (play.muted) mutedText.draw({"mute", "Sound off"}, corner, width, height, 1, below);
    if (play.fps != PlaySettings::Fps::Off) fpsOverlay.draw({{}, fpsLine}, play.fpsOnRight ? Overlay::Place::TopRight : Overlay::Place::TopLeft, width, height);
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
    constexpr const char *WHITE = "#f0f0f0", *GREEN = "#81c784", *YELLOW = "#ffd54f", *ORANGE = "#ffab66", *RED = "#ff7070", *DIM = "#a0a0a4";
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
    row("Speed", speedNumber);
    row("CPU", number(load.cpu, "%", 75, 90), degrees(load.cpuTemperature, 70, 85, 95));
    row("GPU", number(load.gpu, "%", 75, 90), degrees(load.gpuTemperature, 65, 80, 90));
    if (load.appMemory || load.allMemory) row("RAM", "&nbsp;");
    row("&nbsp;&nbsp;App", number(load.appMemory, "%", 75, 90));
    row("&nbsp;&nbsp;Device", number(load.allMemory, "%", 75, 90));
    return table + "</table>";
}

QImage Player::picture() {
    engine().redraw();
    const auto bounds = engine().getPictureBounds();
    const auto across = [](float place, int size) { return std::clamp(int(std::lround((place + 1) / 2 * float(size))), 0, size); };
    const int left = across(bounds.left, width), right = across(bounds.right, width);
    const int top = across(bounds.top, height), bottom = across(bounds.bottom, height);
    QImage image(std::max(1, right - left), std::max(1, bottom - top), QImage::Format_RGBA8888);
    // As the core left them.
    GLint reads = 0, alignment = 4, rowLength = 0, pack = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &reads);
    glGetIntegerv(GL_PACK_ALIGNMENT, &alignment);
    glGetIntegerv(GL_PACK_ROW_LENGTH, &rowLength);
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    glReadPixels(left, height - bottom, image.width(), image.height(), GL_RGBA, GL_UNSIGNED_BYTE, image.bits());
    glBindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(reads));
    glBindBuffer(GL_PIXEL_PACK_BUFFER, GLuint(pack));
    glPixelStorei(GL_PACK_ALIGNMENT, alignment);
    glPixelStorei(GL_PACK_ROW_LENGTH, rowLength);
    // What was just drawn isn't what's on the screen when paused.
    redraw = true;
    return image.flipped(Qt::Vertical).convertToFormat(QImage::Format_RGB32);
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
    QImage picture(width, height, QImage::Format_RGBA8888);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, picture.bits());
    if (!picture.flipped(Qt::Vertical).convertToFormat(QImage::Format_RGB32).save(QString::fromStdString(screenshot))) {
        logLine("The screenshot couldn't be written");
    }
}

} // namespace app
