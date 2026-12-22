// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.

// SDL gives Windows' WinMain and UTF-8 arguments.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstdlib>
#include <exception>
#include <string>

#include "app.h"
#include "catalog/catalog.h"
#include "core.h"
#include "gamefile.h"
#include "platform_sdl.h"
#include "util/files.h"

namespace {

/** For automatic tests: loads every core and prints its version. */
int checkCores(const std::string& folder) {
    int missing = 0;
    for (const auto& core : lemuroid::catalog::cores()) {
        try {
            libretrodroid::Core loaded(lemuroid::files::join(folder, app::coreFileName(core)));
            retro_system_info info {};
            loaded.retro_get_system_info(&info);
            app::logLine("ok " + core.coreName + ": " + info.library_name + " " + info.library_version);
        } catch (const std::exception& problem) {
            app::logLine("FAILED " + core.coreName + ": " + problem.what());
            missing++;
        }
    }
    return missing == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    app::Options options;
    for (int i = 1; i < argc; i++) {
        const std::string argument = argv[i];
        const bool hasValue = i + 1 < argc;
        if (argument == "--data" && hasValue) options.dataFolder = argv[++i];
        else if (argument == "--cores" && hasValue) options.coresFolder = argv[++i];
        else if (argument == "--frames" && hasValue) options.frames = unsigned(std::strtoul(argv[++i], nullptr, 10));
        else if (argument == "--option" && hasValue) {
            const std::string option = argv[++i];
            const auto equals = option.find('=');
            if (equals != std::string::npos) options.coreOptions.push_back({option.substr(0, equals), option.substr(equals + 1)});
        } else if (argument == "--check-cores" && hasValue) return checkCores(argv[++i]);
        else if (argument == "--screenshot" && hasValue) options.screenshot = argv[++i];
        else options.game = argument;
    }
    int result = 1;
    try {
        app::App app(options);
        result = app.run();
    } catch (const std::exception& problem) {
        app::logLine(std::string("Error: ") + problem.what());
        if (!options.frames) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Lemuroid-S", problem.what(), nullptr);
    }
    SDL_Quit();
    return result;
}
