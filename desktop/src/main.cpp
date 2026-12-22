// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.

// SDL runs without its own main().
#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>

#include <QApplication>
#include <QDir>
#include <QIcon>
#include <QMessageBox>
#include <QStandardPaths>
#include <QStyleFactory>
#include <QStyleHints>
#include <QSurfaceFormat>

#include <clocale>
#include <exception>
#include <memory>

#include "catalog/catalog.h"
#include "core.h"
#include "gamefile.h"
#include "mainwindow.h"
#include "platform_sdl.h"
#include "savesimport.h"
#include "util/files.h"

#ifdef _WIN32
// Laptops with two graphics cards: the fast one. The drivers look for these in the .exe.
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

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

/** For automatic tests: the games found in a folder. */
int listGames(const std::string& folder, const app::DataFolder& data, const QString& program) {
    app::Library library(QString::fromStdString(lemuroid::files::join(data.root(), "library.sqlite")), program + "/data/libretro-db.sqlite",
                         QString::fromStdString(data.bios()));
    QObject::connect(&library, &app::Library::scanFinished, qApp, [&](const QString& problem) {
        for (const auto& game : library.games()) {
            app::logLine("game " + game.system->id + " | " + game.title.toStdString() + " | " + game.fileName.toStdString());
        }
        QCoreApplication::exit(problem.isEmpty() ? 0 : 1);
    });
    library.scan({QDir::fromNativeSeparators(QString::fromStdString(folder))});
    return QCoreApplication::exec();
}

/** For automatic tests: imports the saves in a folder or zip, for the games of the last --list-games. */
int importSaves(const std::string& source, const app::DataFolder& data, const QString& program) {
    const app::Library library(QString::fromStdString(lemuroid::files::join(data.root(), "library.sqlite")), program + "/data/libretro-db.sqlite",
                               QString::fromStdString(data.bios()));
    const auto result = app::importSaves(QString::fromStdString(source), data, library, library.games());
    app::logLine("imported " + std::to_string(result.saves) + " saves, " + std::to_string(result.states) + " states, skipped " +
                 std::to_string(result.skipped) + ", unknown " + std::to_string(result.unknown));
    return result.failed ? 1 : 0;
}

/** The whole path: a core may change the folder the program is in. */
std::string clean(const QString& path) {
    return QDir::cleanPath(QDir::current().absoluteFilePath(QDir::fromNativeSeparators(path))).toStdString();
}

const char* const STYLE = R"(
    QListWidget#sidebar { background: palette(window); font-size: 10pt; outline: 0; padding: 6px; }
    QListWidget#sidebar::item { padding: 6px 8px; border-radius: 6px; }
    QListWidget#sidebar::item:selected { background: palette(highlight); color: palette(highlighted-text); }
    QSplitter::handle { background: palette(mid); }
    QLineEdit { padding: 5px 8px; }
)";

} // namespace

int main(int argc, char** argv) {
    SDL_SetMainReady();
    QCoreApplication::setApplicationName("Lemuroid-S");
    QCoreApplication::setOrganizationName("DCXZero");
    // What every core's OpenGL needs; the version is chosen for each game.
    QSurfaceFormat format;
    format.setProfile(QSurfaceFormat::CompatibilityProfile);
    // Without it Qt asks for a "forward compatible" one, which has nothing old either.
    format.setOption(QSurfaceFormat::DeprecatedFunctions);
    format.setSwapBehavior(QSurfaceFormat::DoubleBuffer);
    format.setDepthBufferSize(0);
    format.setStencilBufferSize(0);
    format.setSwapInterval(1);
    QSurfaceFormat::setDefaultFormat(format);
    QApplication application(argc, argv);
    // Qt takes the system's language for everything on Linux: numbers in filters and cores need their point.
    std::setlocale(LC_NUMERIC, "C");
    // The same on every Windows and Linux, light or dark as the system is.
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    application.setStyleSheet(STYLE);
    QApplication::setWindowIcon(QIcon(":/app.png"));

    app::Options options;
    std::string gamesToList, savesToImport;
    const auto arguments = QCoreApplication::arguments();
    for (qsizetype i = 1; i < arguments.size(); i++) {
        const auto& argument = arguments[i];
        const bool hasValue = i + 1 < arguments.size();
        if (argument == "--data" && hasValue) options.dataFolder = clean(arguments[++i]);
        else if (argument == "--cores" && hasValue) options.coresFolder = clean(arguments[++i]);
        else if (argument == "--frames" && hasValue) options.frames = arguments[++i].toUInt();
        else if (argument == "--option" && hasValue) {
            const auto option = arguments[++i].toStdString();
            const auto equals = option.find('=');
            if (equals != std::string::npos) options.coreOptions.push_back({option.substr(0, equals), option.substr(equals + 1)});
        } else if (argument == "--check-cores" && hasValue) return checkCores(clean(arguments[++i]));
        else if (argument == "--list-games" && hasValue) gamesToList = clean(arguments[++i]);
        else if (argument == "--import-saves" && hasValue) savesToImport = clean(arguments[++i]);
        else if (argument == "--library" && hasValue) options.library = clean(arguments[++i]);
        else if (argument == "--screenshot" && hasValue) options.screenshot = clean(arguments[++i]);
        else options.game = clean(argument);
    }

    try {
        const auto program = QCoreApplication::applicationDirPath();
        std::unique_ptr<app::DataFolder> data;
        try {
            data = std::make_unique<app::DataFolder>(options.dataFolder.empty() ? program.toStdString() : options.dataFolder);
        } catch (const std::exception&) {
            if (!options.dataFolder.empty()) throw;
            // Put where programs can't write (Program Files): the user's own folder.
            data = std::make_unique<app::DataFolder>(clean(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)));
        }
        app::openLog(data->logFile());
        if (!gamesToList.empty()) return listGames(gamesToList, *data, program);
        if (!savesToImport.empty()) return importSaves(savesToImport, *data, program);
        app::MainWindow window(options, *data, program);
        window.show();
        if (!options.game.empty()) window.openGame(QString::fromStdString(options.game));
        return QCoreApplication::exec();
    } catch (const std::exception& problem) {
        app::logLine(std::string("Error: ") + problem.what());
        if (!options.frames) QMessageBox::critical(nullptr, "Lemuroid-S", QString::fromUtf8(problem.what()));
        return 1;
    }
}
