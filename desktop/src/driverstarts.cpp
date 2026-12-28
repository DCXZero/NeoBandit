// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "driverstarts.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>

#include "platform_sdl.h"

namespace app {

constexpr int MOST = 2;

void DriverStarts::write(int crashes) {
    QFile counter(QString::fromStdString(file));
    if (counter.open(QIODevice::WriteOnly)) counter.write(QByteArray::number(crashes));
}

bool DriverStarts::begin() {
    if (begun) return true;
    // Until there may be a new driver.
    constexpr int DAYS = 30;
    QFile counter(QString::fromStdString(file));
    before = counter.open(QIODevice::ReadOnly) ? counter.readAll().trimmed().toInt() : 0;
    counter.close();
    if (before >= MOST && QFileInfo(counter).lastModified().daysTo(QDateTime::currentDateTime()) < DAYS) {
        logLine(name + " crashed the last times: it isn't used for now");
        return false;
    }
    write(before + 1);
    begun = std::chrono::steady_clock::now();
    return true;
}

void DriverStarts::cancel() {
    if (before == 0) return worked();
    if (std::exchange(begun, std::nullopt)) write(before);
}

void DriverStarts::failed() {
    begun.reset();
    write(MOST);
}

void DriverStarts::worked() {
    if (std::exchange(begun, std::nullopt)) QFile::remove(QString::fromStdString(file));
}

} // namespace app
