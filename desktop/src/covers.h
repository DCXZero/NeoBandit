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

signals:
    void ready();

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
    void show(const QString& key, const QImage& image);

    const QString root, listFile;
    /** Read the first time a cover is missing. */
    std::unique_ptr<lemuroid::covers::CoverList> list;
    std::once_flag listRead;
    QCache<QString, QPixmap> cache;
    QSet<QString> pending, missing;
    std::deque<Request> waiting;
    int downloading = 0;
    bool downloads = true;
    QNetworkAccessManager* network;
    QThreadPool readers;
};

} // namespace app
