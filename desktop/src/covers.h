// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QCache>
#include <QHash>
#include <QImage>
#include <QObject>
#include <QPixmap>
#include <QSet>
#include <QThreadPool>

#include <deque>
#include <memory>
#include <mutex>

#include "library.h"
#include "library/covers.h"

class QNetworkAccessManager;

namespace app {

/**
 * Box art, in covers/<system>/boxarts/<game>.png as on Android: read from there, else downloaded from
 * libretro (its server, then its copy on GitHub), the closest one it has. Everything slow happens elsewhere: get() returns at
 * once, and ready() tells when there's something to draw.
 */
class Covers : public QObject {
    Q_OBJECT

public:
    /** [list]: the file with the names of the covers libretro has. */
    Covers(QString folder, QString list, QObject* parent = nullptr);
    ~Covers() override;

    /** The game's cover, or null: it's on its way, or there's none. */
    QPixmap get(const Game& game);
    void setDownloads(bool on);
    /** Tries again what wasn't found. */
    void retry();
    /** Waiting for its turn, or on its way. */
    bool isDownloading(const Game& game) const { return online.contains(game.path); }

signals:
    void ready();
    /** Covers of the ones asked for since there were none left that are done, and how many there are. */
    void progress(int done, int all);

private:
    struct Request {
        QString key, folder, title;
        std::string system;
        /** To look for in the folder; and libretro's names for it. */
        QStringList names, online;
        QStringList urls;
        /** What went wrong, other than there being none. */
        QString problem;
        int links = 0;
    };

    void read(Request request);
    /** Where to download it from, the best first. */
    QStringList addresses(const Request& request);
    void queueDownload(Request request);
    void startDownloads();
    void download(Request request);
    void downloadEnded(const QString& key);
    void tellProgress();
    void show(const QString& key, const QImage& image);

    const QString root, listFile;
    /** Read the first time a cover is missing. */
    std::unique_ptr<lemuroid::covers::CoverList> list;
    std::once_flag listRead;
    QCache<QString, QPixmap> cache;
    QSet<QString> pending, missing, online;
    int asked = 0;
    std::deque<Request> waiting;
    int downloading = 0;
    bool downloads = true;
    QNetworkAccessManager* network;
    QThreadPool readers;
};

} // namespace app
