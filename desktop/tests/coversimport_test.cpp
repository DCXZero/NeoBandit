// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "doctest.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "coversimport.h"

namespace {

void put(const QString& path, const QByteArray& text) {
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(text);
}

QByteArray at(const QString& path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("none");
}

} // namespace

TEST_CASE("covers: RetroArch's go to each system's folder, and what was there stays") {
    const QTemporaryDir from, to;
    const auto thumbnails = from.path() + "/thumbnails/";
    put(thumbnails + "Nintendo - Game Boy Advance/Named_Boxarts/Metroid Fusion (USA).png", "cover");
    put(thumbnails + "Nintendo - Game Boy Advance/Named_Snaps/Metroid Fusion (USA).png", "snap");
    put(thumbnails + "Nintendo - Game Boy Advance/Named_Titles/Metroid Fusion (USA).JPG", "title");
    put(thumbnails + "Nintendo - Game Boy Advance/Named_Boxarts/Mr. Driller (USA).png", "new");
    put(thumbnails + "MAME/Named_Boxarts/Metal Slug.png", "arcade");
    put(thumbnails + "Nintendo - Wii/Named_Boxarts/Wii Sports.png", "no");
    put(to.path() + "/gba/boxarts/Mr. Driller (USA).jpg", "old");

    std::atomic<bool> cancelled {false};
    SUBCASE("from RetroArch's folder") {
        const auto result = app::importRetroArchCovers(from.path(), to.path(), cancelled);
        CHECK(result.found);
        CHECK(result.kept == 1);
        CHECK(result.failed == 0);
        CHECK(result.copied == 4);
        CHECK(at(to.path() + "/gba/boxarts/Metroid Fusion (USA).png") == "cover");
        CHECK(at(to.path() + "/gba/screenshots/Metroid Fusion (USA).png") == "snap");
        CHECK(at(to.path() + "/gba/titles/Metroid Fusion (USA).jpg") == "title");
        CHECK(at(to.path() + "/gba/boxarts/Mr. Driller (USA).png") == "none");
        CHECK(QDir(to.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size() == 2);
        CHECK(app::importRetroArchCovers(from.path(), to.path(), cancelled).copied == 0);
    }
    SUBCASE("from the thumbnails folder itself") { CHECK(app::importRetroArchCovers(from.path() + "/thumbnails", to.path(), cancelled).copied == 4); }
    SUBCASE("cancelled") {
        cancelled = true;
        CHECK(app::importRetroArchCovers(from.path(), to.path(), cancelled).copied == 0);
    }
    SUBCASE("says how far it is") {
        int last = -1, files = 0;
        app::importRetroArchCovers(from.path(), to.path(), cancelled, [&](int done, int all) { last = done, files = all; });
        CHECK(last == 0);
        CHECK(files >= 4);
    }
    SUBCASE("another folder") { CHECK_FALSE(app::importRetroArchCovers(to.path(), to.path(), cancelled).found); }
}
