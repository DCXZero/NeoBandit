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

#include "library.h"

class QNetworkAccessManager;

namespace app {

/**
 * Box art, in covers/<system>/boxarts/<game>.png as on Android: read from there, else downloaded from
 * libretro (its server, then its copy on GitHub). Everything slow happens elsewhere: get() returns at
 * once, and ready() tells when there's something to draw.
 */
class Covers : public QObject {
    Q_OBJECT

public:
    explicit Covers(QString folder, QObject* parent = nullptr);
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
        QString key, folder;
        QStringList names;
        QStringList urls;
        int links = 0;
    };

    void read(Request request);
    void queueDownload(Request request);
    void startDownloads();
    void download(Request request);
    void show(const QString& key, const QImage& image);

    const QString root;
    QCache<QString, QPixmap> cache;
    QSet<QString> pending, missing;
    std::deque<Request> waiting;
    int downloading = 0;
    bool downloads = true;
    QNetworkAccessManager* network;
    QThreadPool readers;
};

} // namespace app
