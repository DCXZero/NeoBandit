// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "vulkanstarts.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>

#include "platform_sdl.h"

namespace app {

constexpr int MOST = 2;

void VulkanStarts::write(int crashes) {
    QFile counter(QString::fromStdString(file));
    if (counter.open(QIODevice::WriteOnly)) counter.write(QByteArray::number(crashes));
}

bool VulkanStarts::begin() {
    if (begun) return true;
    // Until there may be a new driver.
    constexpr int DAYS = 30;
    QFile counter(QString::fromStdString(file));
    before = counter.open(QIODevice::ReadOnly) ? counter.readAll().trimmed().toInt() : 0;
    counter.close();
    if (before >= MOST && QFileInfo(counter).lastModified().daysTo(QDateTime::currentDateTime()) < DAYS) {
        logLine("Vulkan crashed the last times: games are drawn with OpenGL");
        return false;
    }
    write(before + 1);
    begun = std::chrono::steady_clock::now();
    return true;
}

void VulkanStarts::cancel() {
    if (before == 0) return worked();
    if (std::exchange(begun, std::nullopt)) write(before);
}

void VulkanStarts::failed() {
    begun.reset();
    write(MOST);
}

void VulkanStarts::worked() {
    if (std::exchange(begun, std::nullopt)) QFile::remove(QString::fromStdString(file));
}

} // namespace app
