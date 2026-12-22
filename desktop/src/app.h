// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <SDL3/SDL.h>

#include <chrono>
#include <memory>
#include <optional>
#include <string>

#include "controls.h"
#include "datafolder.h"
#include "overlay.h"
#include "session.h"

namespace app {

struct Options {
    std::string game;
    /** Empty: next to the program. */
    std::string dataFolder, coresFolder;
    /** For automatic tests: quit after this many frames, with no windows to click. */
    std::optional<unsigned> frames;
    std::string screenshot;
    /** Core options set over the app's. */
    std::vector<lemuroid::catalog::CoreVariable> coreOptions;
};

/** The window: opens games, runs them and answers the keys. */
class App {
public:
    explicit App(Options options);
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    /** Runs until the window is closed. Returns the program's exit code. */
    int run();

private:
    void readSettings();
    void writeSettings();
    void createContext();
    void open(const std::string& path);
    void close();
    const lemuroid::catalog::GameSystem* ask(const std::string& fileName, const std::vector<const lemuroid::catalog::GameSystem*>& systems);
    void showOpenDialog();
    void error(const std::string& text);
    void tell(const std::string& text);

    void handle(const SDL_Event& event);
    bool shortcut(const SDL_KeyboardEvent& key);
    void nextFilter();
    void setPaused(bool pause);
    void updatePause();
    void toggleFullscreen();

    void drawFrame();
    void drawIdle();
    void drawTexts();
    void present();
    void updateRefreshRate();
    void takeScreenshot();
    static bool SDLCALL whileDragging(void* self, SDL_Event* event);

    Options options;
    std::unique_ptr<DataFolder> data;
    std::string coresFolder;
    std::string filter = "auto";
    bool fullscreen = false;

    SDL_Window* window = nullptr;
    SDL_GLContext context = nullptr;
    Controls controls;
    Overlay messageText, centerText, fpsText;
    std::unique_ptr<Session> session;

    bool quit = false, failed = false;
    bool pausedByUser = false, inBackground = false, paused = false;
    bool help = false, showFps = false, redraw = true, drawing = false;
    bool fastForward = false;
    int slot = 0;
    unsigned framesRun = 0;

    std::string message;
    std::chrono::steady_clock::time_point messageEnd;

    /** Watches that the screen really sets the pace. */
    float refreshRate = 60;
    bool vsync = true;
    unsigned framesTimed = 0;
    uint32_t emulatedBefore = 0;
    std::string fpsLine;
    std::chrono::steady_clock::time_point timingStart;
};

} // namespace app
