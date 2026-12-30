// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "versionreport.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include <QFile>
#include <QGuiApplication>
#include <QLocale>
#include <QScreen>
#include <QSettings>
#include <QSysInfo>
#include <QThread>

#include <cmath>

#include "graphicsapi.h"
#include "settings.h"
#include "translate.h"
#include "updates.h"

namespace app {

namespace {

#ifdef _WIN32

QString processor() {
    return QSettings("HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", QSettings::NativeFormat).value("ProcessorNameString").toString().simplified();
}

double memoryBytes() {
    MEMORYSTATUSEX all {};
    all.dwLength = sizeof all;
    return GlobalMemoryStatusEx(&all) ? double(all.ullTotalPhys) : 0;
}

/** What else there's to know about how it runs. */
QString around() { return {}; }

#else

/** The first [name] of a file with "name : value" lines. */
QString valueIn(const QString& path, const QByteArray& name) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    // All at once: these files say they're empty.
    for (const auto& line : file.readAll().split('\n')) {
        if (line.startsWith(name)) return QString::fromUtf8(line.mid(line.indexOf(':') + 1)).simplified();
    }
    return {};
}

QString processor() { return valueIn("/proc/cpuinfo", "model name"); }
double memoryBytes() { return valueIn("/proc/meminfo", "MemTotal").section(' ', 0, 0).toDouble() * 1024; }

QString around() {
    QStringList all;
    for (const char* name : {"XDG_CURRENT_DESKTOP", "XDG_SESSION_TYPE"}) if (const auto value = qEnvironmentVariable(name); !value.isEmpty()) all << value;
    if (qEnvironmentVariableIsSet("APPIMAGE")) all << "AppImage";
    return all.join(", ");
}

#endif

} // namespace

QString computerReport() {
    QStringList lines;
    lines << QString("NeoBandit %1, cores %2, Qt %3").arg(APP_VERSION, CORES_VERSION, qVersion());
    lines << QSysInfo::prettyProductName() + " (" + QSysInfo::kernelVersion() + "), " + QSysInfo::currentCpuArchitecture();
    if (const auto more = around(); !more.isEmpty()) lines.last() += ", " + more;
    const auto name = processor();
    lines << "CPU: " + (name.isEmpty() ? QString() : name + ", ") + QString::number(QThread::idealThreadCount()) + " threads";
    lines << "RAM: " + QString::number(memoryBytes() / (1 << 30), 'f', 1) + " GB";
    for (const auto* screen : QGuiApplication::screens()) {
        const auto ratio = screen->devicePixelRatio();
        const auto size = (QSizeF(screen->size()) * ratio).toSize();
        lines << QString("Screen: %1x%2, %3 Hz, %4%").arg(size.width()).arg(size.height()).arg(std::lround(screen->refreshRate())).arg(std::lround(ratio * 100));
    }
    lines << "Language: " + languageInUse() + ", the system's: " + QLocale::system().name();
    return lines.join('\n');
}

QString versionReport(const Settings& settings, const std::vector<Controls::Gamepad>& gamepads, bool fullScreenUi) {
    const auto api = settings.graphicsApi();
    const QString chosen = api == GraphicsApi::Automatic ? "Automatic" : nameOf(api);
    auto used = QString::fromStdString(graphicsUsed());
    if (used.isEmpty()) {
        // No game yet: what there is.
        QStringList cards;
        for (const auto& each : graphicsCards()) cards << QString::fromStdString(each);
        used = cards.join(", ");
    }
    QStringList names;
    for (const auto& each : gamepads) names << QString::fromStdString(each.name);
    return computerReport() + "\nGraphics: " + used + " (setting: " + chosen + ")\nGamepads: " + (names.isEmpty() ? "none" : names.join(", ")) +
           "\nUI: " + (fullScreenUi ? "full screen" : "window");
}

} // namespace app
