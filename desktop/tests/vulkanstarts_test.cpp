// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "doctest.h"

#include <QDateTime>
#include <QFile>
#include <QTemporaryDir>

#include "vulkanstarts.h"

using app::VulkanStarts;

TEST_CASE("Vulkan is left after two starts that crashed") {
    const QTemporaryDir folder;
    const auto file = folder.filePath("starts.txt");
    // Each one is a run of the app; those that don't say that it worked crashed.
    const auto start = [&] { return VulkanStarts(file.toStdString()).begin(); };
    CHECK(start());
    {
        VulkanStarts good(file.toStdString());
        CHECK(good.begin());
        CHECK(good.since());
        // Another game before it's known.
        CHECK(good.begin());
        good.worked();
        CHECK(!good.since());
        CHECK(!QFile::exists(file));
    }
    CHECK(start());
    CHECK(start());
    CHECK(!start());
    CHECK(!start());
    {
        VulkanStarts all(file.toStdString());
        QFile::remove(file);
        CHECK(all.begin());
        all.cancel();
        CHECK(!QFile::exists(file));
        CHECK(start());
        // Only looked at: the crash before it still counts.
        CHECK(all.begin());
        all.cancel();
        CHECK(!all.since());
        CHECK(start());
        CHECK(!start());
        QFile::remove(file);
        CHECK(all.begin());
        all.failed();
        CHECK(!start());
    }
    // A month later there may be a new driver.
    QFile old(file);
    REQUIRE(old.open(QIODevice::ReadWrite));
    REQUIRE(old.setFileTime(QDateTime::currentDateTime().addDays(-31), QFileDevice::FileModificationTime));
    old.close();
    CHECK(start());
    CHECK(!start());
}
