// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.

// SDL runs without its own main().
#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>

#include <QApplication>
#include <QFontDatabase>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QLocale>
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
#include "messages.h"
#include "platform_sdl.h"
#include "savesimport.h"
#include "util/files.h"
#include "settings.h"
#include "translate.h"
#include "versionreport.h"

#ifdef _WIN32
#include <windows.h>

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
    app::Library library(QString::fromStdString(data.libraryFile()), QString::fromStdString(data.playedFile()), program + "/data/libretro-db.sqlite",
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
    const app::Library library(QString::fromStdString(data.libraryFile()), QString::fromStdString(data.playedFile()), program + "/data/libretro-db.sqlite",
                               QString::fromStdString(data.bios()));
    const auto result = app::importSaves(QString::fromStdString(source), data, library, library.games());
    app::logLine("imported " + std::to_string(result.saves) + " saves, " + std::to_string(result.states) + " states, skipped " +
                 std::to_string(result.skipped) + ", unknown " + std::to_string(result.unknown));
    return result.failed ? 1 : 0;
}

/**
 * Documents/NeoBandit, and AppData/Local/NeoBandit for what can be made again. All in one place with --data,
 * or next to the program when there is a file called portable.txt there.
 */
std::unique_ptr<app::DataFolder> findData(const std::string& asked, const QString& program, std::string& problem) {
    if (!asked.empty()) return std::make_unique<app::DataFolder>(asked, asked);
    // An AppImage's own folder can't be written to: the one the AppImage is in. (APPIMAGE may also be another program's, that started this one.)
    const auto image = qEnvironmentVariable("APPIMAGE");
    const auto beside = !image.isEmpty() && QFileInfo(qEnvironmentVariable("APPDIR")) == QFileInfo(program) ? QFileInfo(image).absolutePath() : program;
    if (QFileInfo::exists(beside + "/portable.txt")) return std::make_unique<app::DataFolder>(beside.toStdString(), beside.toStdString());
    const auto in = [](QStandardPaths::StandardLocation place) { return (QStandardPaths::writableLocation(place) + '/' + QCoreApplication::applicationName()).toStdString(); };
    const auto documents = in(QStandardPaths::DocumentsLocation), local = in(QStandardPaths::GenericDataLocation);
    try {
        return std::make_unique<app::DataFolder>(documents, local);
    } catch (const std::exception&) {
        // Windows' ransomware protection keeps unknown programs out of Documents.
        problem = app::tl("NeoBandit can't write to %1").arg(QDir::toNativeSeparators(QString::fromStdString(documents))).toStdString() +
                  "\n\n" + app::tls("Your saves and settings are in this folder until it can:") + '\n' + QDir::toNativeSeparators(QString::fromStdString(local)).toStdString();
        return std::make_unique<app::DataFolder>(local, local);
    }
}

/** The whole path: a core may change the folder the program is in. */
std::string clean(const QString& path) {
    return QDir::cleanPath(QDir::current().absoluteFilePath(QDir::fromNativeSeparators(path))).toStdString();
}

} // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    // For the installer, which can't replace the program while it's open. Windows closes it at the end.
    CreateMutexW(nullptr, FALSE, L"NeoBandit");
#endif
    SDL_SetMainReady();
    QCoreApplication::setApplicationName("NeoBandit");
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
    // To know when the graphics card's driver crashed (Player::graphicsCrashed).
    format.setOption(QSurfaceFormat::ResetNotification);
    QSurfaceFormat::setDefaultFormat(format);
    QApplication application(argc, argv);
    // Qt takes the system's language for everything on Linux: numbers in filters and cores need their point.
    std::setlocale(LC_NUMERIC, "C");
    // The same on every Windows and Linux. Its colours: applyTheme().
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    // For the letters of withSymbols(), whatever font a text has.
    if (const int font = QFontDatabase::addApplicationFont(":/fonts/symbols.ttf"); font >= 0) {
        QFontDatabase::setApplicationFallbackFontFamilies(QChar::Script_Common, QFontDatabase::applicationFontFamilies(font));
    }
    QApplication::setWindowIcon(QIcon(":/app.png"));
#ifdef __linux__
    // The name of desktop/linux's .desktop file, so the desktop knows whose the windows are.
    QGuiApplication::setDesktopFileName("io.github.dcxzero.NeoBandit");
#endif

    app::Options options;
    std::string gamesToList, savesToImport;
    const auto arguments = QCoreApplication::arguments();
    for (qsizetype i = 1; i < arguments.size(); i++) {
        const auto& argument = arguments[i];
        const bool hasValue = i + 1 < arguments.size();
        if (argument == "--data" && hasValue) options.dataFolder = clean(arguments[++i]);
        else if (argument == "--cores" && hasValue) options.coresFolder = clean(arguments[++i]);
        else if (argument == "--frames" && hasValue) options.frames = arguments[++i].toUInt();
        else if (argument == "--restart") options.fromStart = true;
        else if (argument == "--fullscreen-ui") options.bigScreen = true;
        else if (argument == "--touch") options.touch = true;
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

    int result = 1;
    try {
        const auto program = QCoreApplication::applicationDirPath();
        std::string problem;
        const auto data = findData(options.dataFolder, program, problem);
        app::openLog(data->logFile());
        app::loadLanguage(app::Settings(QString::fromStdString(data->settingsFile())).language());
        QApplication::setLayoutDirection(QLocale(app::languageInUse()).textDirection());
        if (!gamesToList.empty()) result = listGames(gamesToList, *data, program);
        else if (!savesToImport.empty()) result = importSaves(savesToImport, *data, program);
        else {
            app::logLine(app::computerReport().toStdString());
            app::MainWindow window(options, *data, program);
            window.start();
            if (!problem.empty() && !options.frames) app::warn(&window, QString::fromStdString(problem));
            if (!options.game.empty()) window.openGame(QString::fromStdString(options.game), nullptr, options.fromStart);
            result = QCoreApplication::exec();
        }
    } catch (const std::exception& problem) {
        app::logLine(std::string("Error: ") + problem.what());
        if (!options.frames) QMessageBox::critical(nullptr, "NeoBandit", QString::fromUtf8(problem.what()));
    }
    app::closeLog();
    return result;
}
