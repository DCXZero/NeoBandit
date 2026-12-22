// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "app.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <stdexcept>

#include "gl.h"
#include "libretrodroid.h"
#include "platform_sdl.h"
#include "saves/saves.h"
#include "util/files.h"

namespace files = lemuroid::files;
using libretrodroid::LibretroDroid;
using std::chrono::steady_clock;

namespace app {

namespace {

constexpr const char* NAME = "Lemuroid-S";
constexpr const char* WELCOME = "Lemuroid-S\n\nCtrl+O: open a game\nor drop one here\n\nF1: keys";
constexpr const char* HELP =
    "Keys\n"
    "\n"
    "Arrows        D-pad (stick on N64, 3DS, Dreamcast)\n"
    "Z X A S       B A Y X\n"
    "Q W, 1 2      L R, L2 R2\n"
    "3 4           L3 R3\n"
    "Enter         Start\n"
    "Right Shift   Select\n"
    "I J K L       The other of D-pad and left stick\n"
    "Numpad 8462   Right stick, N64 C buttons\n"
    "Mouse         Touch screen\n"
    "\n"
    "Space (hold)  Fast-forward\n"
    "P             Pause\n"
    "F2            Video filter\n"
    "F3            FPS\n"
    "F5, F8        Save state, load state\n"
    "F6            Next disc\n"
    "F7            Next state slot\n"
    "F9            Reset the game\n"
    "F11           Full screen\n"
    "Ctrl+O        Open a game\n"
    "\n"
    "DOS games get every key: hold Ctrl for these";
constexpr std::array<std::pair<const char*, const char*>, 7> FILTERS = {{
    {"auto", "Auto"}, {"hd", "HD mode"}, {"crt", "CRT"}, {"lcd", "LCD"}, {"smooth", "Smooth"}, {"sharp", "Sharp"}, {"scale2x", "Scale2x"},
}};
constexpr unsigned FAST_FORWARD_SPEED = 4;

Uint32 openFileEvent() {
    static const Uint32 type = SDL_RegisterEvents(1);
    return type;
}

/** With / only, and none at the end. */
std::string cleaned(std::string path) {
#ifdef _WIN32
    std::replace(path.begin(), path.end(), '\\', '/');
#endif
    while (path.size() > 1 && path.back() == '/') path.pop_back();
    return path;
}

} // namespace

App::App(Options given) : options(std::move(given)) {
    SDL_SetAppMetadata(NAME, "0.1", "app.dcxzero.lemuroids");
    // About 10 ms of sound at a time.
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) throw std::runtime_error(std::string("SDL: ") + SDL_GetError());
    // Without sound the game still plays.
    SDL_InitSubSystem(SDL_INIT_AUDIO);

    const char* base = SDL_GetBasePath();
    const std::string program = cleaned(base != nullptr ? base : ".");
    coresFolder = options.coresFolder.empty() ? files::join(program, "cores") : cleaned(options.coresFolder);
    try {
        data = std::make_unique<DataFolder>(options.dataFolder.empty() ? program : cleaned(options.dataFolder));
    } catch (const std::exception&) {
        if (!options.dataFolder.empty()) throw;
        // Put where programs can't write (Program Files): the user's own folder.
        char* own = SDL_GetPrefPath("DCXZero", NAME);
        if (own == nullptr) throw;
        const std::string folder = cleaned(own);
        SDL_free(own);
        data = std::make_unique<DataFolder>(folder);
    }
    openLog(data->logFile());
    readSettings();

    window = SDL_CreateWindow(NAME, 1024, 768, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY |
                              (fullscreen ? SDL_WINDOW_FULLSCREEN : SDL_WindowFlags(0)));
    if (window == nullptr) throw std::runtime_error(std::string("The window couldn't be made: ") + SDL_GetError());
    SDL_SetWindowMinimumSize(window, 320, 240);
    createContext();
    SDL_AddEventWatch(&App::whileDragging, this);
}

App::~App() {
    SDL_RemoveEventWatch(&App::whileDragging, this);
    close();
    writeSettings();
    if (context != nullptr) SDL_GL_DestroyContext(context);
    if (window != nullptr) SDL_DestroyWindow(window);
}

/** A new one for each game: nothing one core leaves behind reaches the next. */
void App::createContext() {
    for (auto* overlay : {&messageText, &centerText, &fpsText}) overlay->forget();
    if (context != nullptr) SDL_GL_DestroyContext(context);
    context = nullptr;
    // The driver gives its newest version compatible with the one asked for; some only give the
    // newest features when asked, so from the top.
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
    for (const auto& [major, minor] : {std::pair{4, 6}, {4, 3}, {3, 3}, {3, 0}}) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, major);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, minor);
        context = SDL_GL_CreateContext(window);
        if (context != nullptr) break;
    }
    if (context == nullptr) {
        throw std::runtime_error("This computer's graphics driver doesn't offer OpenGL 3.\nUpdating the driver may help.");
    }
    libretrodroid::desktopgl::load();
    auto text = [](GLenum name) {
        const auto* value = reinterpret_cast<const char*>(glGetString(name));
        return std::string(value != nullptr ? value : "?");
    };
    logLine("Graphics: " + text(GL_RENDERER) + ", OpenGL " + text(GL_VERSION));
    vsync = SDL_GL_SetSwapInterval(1);
    updateRefreshRate();
}

void App::readSettings() {
    std::ifstream file(files::pathOf(data->settingsFile()));
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto equals = line.find('=');
        if (equals == std::string::npos) continue;
        const auto key = line.substr(0, equals), value = line.substr(equals + 1);
        if (key == "filter" && std::any_of(FILTERS.begin(), FILTERS.end(), [&](const auto& known) { return value == known.first; })) {
            filter = value;
        } else if (key == "fullscreen") {
            fullscreen = value == "1";
        } else if (key == "fps") {
            showFps = value == "1";
        }
    }
}

void App::writeSettings() {
    const std::string text = "filter=" + filter + "\nfullscreen=" + (fullscreen ? "1" : "0") + "\nfps=" + (showFps ? "1" : "0") + "\n";
    writeFile(data->settingsFile(), text.data(), text.size());
}

// Games

void App::open(const std::string& path) {
    try {
        auto game = openGameFile(path, *data, [this](const auto& name, const auto& systems) { return ask(name, systems); });
        if (!game) return;
        close();
        createContext();
        int width = 0, height = 0;
        SDL_GetWindowSizeInPixels(window, &width, &height);
        session = std::make_unique<Session>(std::move(*game), *data, coresFolder, options.coreOptions, filter, vsync ? refreshRate : 0, width, height);
        controls.setGame(session->game().system, session->game().config);
        SDL_SetWindowTitle(window, (session->game().title() + " - " + NAME).c_str());
        pausedByUser = paused = fastForward = false;
        slot = 0;
        framesTimed = 0;
        updatePause();
    } catch (const std::exception& problem) {
        error(problem.what());
    }
    redraw = true;
}

void App::close() {
    if (!session) return;
    controls.releaseAll();
    session.reset();
    controls.setGame(nullptr, nullptr);
    SDL_SetWindowTitle(window, NAME);
    redraw = true;
}

const lemuroid::catalog::GameSystem* App::ask(const std::string& fileName, const std::vector<const lemuroid::catalog::GameSystem*>& systems) {
    if (options.frames) return nullptr;
    std::vector<std::string> names;
    std::vector<SDL_MessageBoxButtonData> buttons;
    names.reserve(systems.size());
    for (const auto* system : systems) {
        // "Sony - PlayStation" -> "PlayStation"
        const auto& name = system->libretroFullName;
        const auto dash = name.find(" - ");
        names.push_back(dash == std::string::npos ? name : name.substr(dash + 3));
    }
    for (size_t i = 0; i < names.size(); i++) buttons.push_back({0, int(i), names[i].c_str()});
    buttons.push_back({SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, -1, "Cancel"});
    const std::string text = "Which system is this game for?\n" + fileName +
            "\n\nGames in a folder named after their system (\"PSX\", \"Dreamcast\") open without asking.";
    const SDL_MessageBoxData box { SDL_MESSAGEBOX_INFORMATION, window, NAME, text.c_str(), int(buttons.size()), buttons.data(), nullptr };
    int chosen = -1;
    if (!SDL_ShowMessageBox(&box, &chosen) || chosen < 0) return nullptr;
    return systems[size_t(chosen)];
}

void App::showOpenDialog() {
    std::string patterns;
    for (const auto& extension : gameExtensions()) patterns += (patterns.empty() ? "" : ";") + extension;
    // The dialog reads them after this returns.
    static std::string games;
    games = patterns;
    static const SDL_DialogFileFilter filters[2] = {{"Games", games.c_str()}, {"All files", "*"}};
    SDL_ShowOpenFileDialog([](void*, const char* const* chosen, int) {
        if (chosen == nullptr) logLine(std::string("The open window failed: ") + SDL_GetError());
        if (chosen == nullptr || chosen[0] == nullptr) return;
        // Maybe on another thread: the main one opens it.
        SDL_Event event {};
        event.type = openFileEvent();
        event.user.data1 = SDL_strdup(chosen[0]);
        SDL_PushEvent(&event);
    }, nullptr, window, filters, 2, nullptr, false);
}

void App::error(const std::string& text) {
    failed = true;
    logLine("Error: " + text);
    if (!options.frames) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, NAME, text.c_str(), window);
}

void App::tell(const std::string& text) {
    if (text.empty()) return;
    message = text;
    messageEnd = steady_clock::now() + std::chrono::seconds(3);
    redraw = true;
}

// Input

void App::handle(const SDL_Event& event) {
    if (event.type == openFileEvent()) {
        char* path = static_cast<char*>(event.user.data1);
        open(path);
        SDL_free(path);
        return;
    }
    switch (event.type) {
        case SDL_EVENT_QUIT:
            quit = true;
            return;
        case SDL_EVENT_DROP_FILE:
            open(event.drop.data);
            return;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            if (session) LibretroDroid::getInstance().onSurfaceChanged(unsigned(event.window.data1), unsigned(event.window.data2));
            redraw = true;
            return;
        case SDL_EVENT_WINDOW_EXPOSED:
            redraw = true;
            return;
        case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
        case SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED:
            updateRefreshRate();
            return;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
        case SDL_EVENT_WINDOW_MINIMIZED:
            inBackground = true;
            updatePause();
            return;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
        case SDL_EVENT_WINDOW_RESTORED:
            inBackground = false;
            updatePause();
            return;
        case SDL_EVENT_KEY_DOWN:
            if (shortcut(event.key)) return;
            break;
        case SDL_EVENT_KEY_UP:
            if (event.key.scancode == SDL_SCANCODE_SPACE && fastForward) {
                fastForward = false;
                LibretroDroid::getInstance().setFrameSpeed(1);
            }
            break;
        default:
            break;
    }
    // Gamepads come and go with no game too.
    const bool device = event.type == SDL_EVENT_GAMEPAD_ADDED || event.type == SDL_EVENT_GAMEPAD_REMOVED;
    if (device || (session && !paused)) controls.handle(event, window);
}

bool App::shortcut(const SDL_KeyboardEvent& key) {
    const bool control = (key.mod & SDL_KMOD_CTRL) != 0, alt = (key.mod & SDL_KMOD_ALT) != 0;
    if (control && key.key == SDLK_O) {
        if (!key.repeat) showOpenDialog();
        return true;
    }
    if (alt && key.key == SDLK_RETURN) {
        if (!key.repeat) toggleFullscreen();
        return true;
    }
    if (session && controls.usesKeyboard() && !control && !paused) return false;

    switch (key.key) {
        case SDLK_F1: if (!key.repeat) { help = !help; redraw = true; } return true;
        case SDLK_F3: if (!key.repeat) { showFps = !showFps; redraw = true; } return true;
        case SDLK_F11: if (!key.repeat) toggleFullscreen(); return true;
        case SDLK_ESCAPE:
            if (help) { help = false; redraw = true; return true; }
            if (fullscreen) { toggleFullscreen(); return true; }
            return false;
        default: break;
    }
    if (!session) return false;
    auto& engine = LibretroDroid::getInstance();
    if (key.scancode == SDL_SCANCODE_SPACE) {
        if (!key.repeat && !paused && session->game().system->fastForwardSupport) {
            fastForward = true;
            engine.setFrameSpeed(FAST_FORWARD_SPEED);
        }
        return true;
    }
    if (key.repeat) return key.key >= SDLK_F1 && key.key <= SDLK_F12;
    const auto slotName = std::to_string(slot + 1);
    switch (key.key) {
        case SDLK_P: setPaused(!pausedByUser); return true;
        case SDLK_F2: nextFilter(); return true;
        case SDLK_F5: tell(session->saveState(slot) ? "Saved state " + slotName : "State not saved"); return true;
        case SDLK_F8: tell(session->loadState(slot) ? "Loaded state " + slotName : "No state " + slotName + " that can be loaded"); return true;
        case SDLK_F6:
            if (const auto disk = session->nextDisk()) tell("Disc " + std::to_string(*disk));
            else tell("This game has a single disc");
            return true;
        case SDLK_F7:
            slot = (slot + 1) % lemuroid::saves::MAX_STATES;
            tell("State slot " + std::to_string(slot + 1));
            return true;
        case SDLK_F9: engine.reset(); tell("Reset"); return true;
        default: return false;
    }
}

void App::nextFilter() {
    auto current = std::find_if(FILTERS.begin(), FILTERS.end(), [&](const auto& known) { return filter == known.first; });
    if (current == FILTERS.end() || ++current == FILTERS.end()) current = FILTERS.begin();
    filter = current->first;
    session->setFilter(filter);
    tell(std::string("Video filter: ") + current->second);
}

void App::setPaused(bool pause) {
    pausedByUser = pause;
    updatePause();
}

void App::updatePause() {
    // Tests run whether or not their window is in front.
    const bool pause = session && (pausedByUser || (inBackground && !options.frames));
    if (pause == paused) return;
    paused = pause;
    redraw = true;
    if (!session) return;
    controls.releaseAll();
    if (paused) {
        if (fastForward) LibretroDroid::getInstance().setFrameSpeed(1);
        fastForward = false;
        session->pause();
    } else {
        session->resume();
        framesTimed = 0;
    }
}

void App::toggleFullscreen() {
    if (!SDL_SetWindowFullscreen(window, !fullscreen)) return;
    fullscreen = !fullscreen;
}

// Drawing

int App::run() {
    if (!options.game.empty()) open(options.game);
    while (!quit) {
        SDL_Event event;
        const bool idle = !session || paused;
        // With nothing to draw it sleeps until something happens.
        if (idle && !redraw && !options.frames) {
            if (SDL_WaitEventTimeout(&event, message.empty() ? -1 : 100)) handle(event);
        }
        while (!quit && SDL_PollEvent(&event)) handle(event);
        if (quit) break;
        if (session && !paused) drawFrame();
        else if (redraw || !message.empty()) drawIdle();
        if (options.frames && (!session || framesRun >= *options.frames)) break;
    }
    if (!options.screenshot.empty()) takeScreenshot();
    return failed ? 1 : 0;
}

void App::drawFrame() {
    if (drawing) return;
    drawing = true;
    controls.send();
    session->step();
    tell(session->takeMessage());
    LibretroDroid::getInstance().handleRumbleUpdates([this](int player, float weak, float strong) {
        controls.rumble(player, weak, strong);
    });
    drawTexts();
    framesRun++;
    present();
    drawing = false;
}

void App::drawIdle() {
    if (session) {
        // The game's picture is still in the window, except after a change of size: a frame draws it.
        if (redraw) session->step();
    } else {
        int width = 0, height = 0;
        SDL_GetWindowSizeInPixels(window, &width, &height);
        clearWindow(width, height);
    }
    redraw = false;
    drawTexts();
    present();
}

void App::drawTexts() {
    int width = 0, height = 0;
    SDL_GetWindowSizeInPixels(window, &width, &height);
    if (!message.empty() && steady_clock::now() > messageEnd) {
        message.clear();
        redraw = true;
    }
    if (help) centerText.draw(HELP, Overlay::Place::Center, width, height);
    else if (!session) centerText.draw(WELCOME, Overlay::Place::Center, width, height);
    else if (paused) centerText.draw("Paused", Overlay::Place::Center, width, height);
    if (!message.empty()) messageText.draw(message, Overlay::Place::Bottom, width, height);
    else if (showFps && session) fpsText.draw(fpsLine, Overlay::Place::Bottom, width, height);
}

void App::present() {
    SDL_GL_SwapWindow(window);
    if (!session || paused) return;

    const auto now = steady_clock::now();
    uint32_t emulated = 0, pictures = 0;
    double gameFps = 0;
    LibretroDroid::getInstance().getFrameCounters(&emulated, &pictures, &gameFps);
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
            LibretroDroid::getInstance().setScreenRefreshRate(0);
        }
        framesTimed = 0;
        return;
    }
    framesTimed++;
}

void App::updateRefreshRate() {
    const auto* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    if (mode != nullptr && mode->refresh_rate > 0) refreshRate = mode->refresh_rate;
    logLine("Screen: " + std::to_string(refreshRate) + " Hz, vsync " + (vsync ? "on" : "off"));
    if (session && vsync) LibretroDroid::getInstance().setScreenRefreshRate(refreshRate);
}

/** Windows stops the app's loop while the window is moved or resized: SDL asks for pictures from here. */
bool SDLCALL App::whileDragging(void* self, SDL_Event* event) {
    auto& app = *static_cast<App*>(self);
    if (event->type != SDL_EVENT_WINDOW_EXPOSED || event->window.data1 != 1 || !SDL_IsMainThread()) return true;
    if (!app.session || app.paused || app.drawing) return true;
    int width = 0, height = 0;
    SDL_GetWindowSizeInPixels(app.window, &width, &height);
    LibretroDroid::getInstance().onSurfaceChanged(unsigned(width), unsigned(height));
    app.drawFrame();
    return true;
}

void App::takeScreenshot() {
    int width = 0, height = 0;
    SDL_GetWindowSizeInPixels(window, &width, &height);
    SDL_Surface* surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
    if (surface == nullptr) return;
    if (session) session->step();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, surface->pixels);
    SDL_FlipSurface(surface, SDL_FLIP_VERTICAL);
    if (!SDL_SaveBMP(surface, options.screenshot.c_str())) logLine(std::string("Screenshot: ") + SDL_GetError());
    SDL_DestroySurface(surface);
}

} // namespace app
