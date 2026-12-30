// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QString>
#include <QStringList>

#include <atomic>
#include <functional>

namespace app {

struct CoversImport {
    int copied = 0;
    /** There were already pictures with their names. */
    int kept = 0;
    /** Couldn't be written. */
    int failed = 0;
    /** The folder has RetroArch's folders in it, of systems the app runs. */
    bool found = false;
};

/**
 * Copies RetroArch's artwork (thumbnails/<libretro's system name>/Named_Boxarts, Named_Snaps and Named_Titles) into [covers].
 * [source]: that folder, or RetroArch's own. Slow: on its own thread, until [cancelled]. [progress]: of how many files, now and then.
 */
CoversImport importRetroArchCovers(const QString& source, const QString& covers, const std::atomic<bool>& cancelled, const std::function<void(int done, int all)>& progress = {});

/** RetroArch's own on this computer, where it usually is, with something in one of these folders of it; empty: it isn't there. */
QString retroArchFolder(const QStringList& with);
/** Where RetroArch usually keeps them on this computer; empty: it isn't there. */
QString retroArchThumbnails();

} // namespace app
