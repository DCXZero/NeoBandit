// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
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

#include "artwork.h"
#include "library.h"
#include "library/covers.h"

class QNetworkAccessManager;

namespace app {

/**
 * Box art, screenshots or title screens, in covers/<system>/boxarts/<game>.png as on Android: read from there, else downloaded from
 * libretro (its server, then its copy on GitHub), the closest one it has. Everything slow happens elsewhere: get() returns at
 * once, and ready() tells when there's something to draw.
 */
class Covers : public QObject {
    Q_OBJECT

public:
    /** [ownFolder]: the covers the user chose. [list]: the file with the names of the covers libretro has. */
    Covers(QString folder, QString ownFolder, QString list, QObject* parent = nullptr);
    ~Covers() override;

    /** The game's cover, or null: it's on its way, or there's none. */
    QPixmap get(const Game& game);
    /** The user's own cover for a game, whatever the type of artwork. */
    bool hasOwn(const Game& game) const;
    /** From a picture file. False: it isn't one, or it couldn't be copied. */
    bool setOwn(const Game& game, const QString& picture);
    void removeOwn(const Game& game);
    void setDownloads(bool on);
    /** Of artworks(); [own]: of the systems (their database names) that have another. */
    void setArtwork(const QString& id, const QHash<QString, QString>& own);
    /** Downloads the ones that aren't in the folder, without waiting for each to be on the screen. */
    void downloadAll(const std::vector<Game>& games);
    /** Tries again what wasn't found. */
    void retry();
    /** Waiting for its turn, or on its way. */
    bool isDownloading(const Game& game) const { return online.contains(keyOf(game)); }

signals:
    void ready();
    /** Covers of the ones asked for since there were none left that are done, and how many there are. */
    void progress(int done, int all);

private:
    struct Request {
        const Artwork* kind = nullptr;
        QString key, folder, title, own;
        std::string system;
        /** To look for in the folder; and libretro's names for it. */
        QStringList names, online;
        QStringList urls;
        /** What went wrong, other than there being none. */
        QString problem;
        int links = 0;
        /** Not for the screen: it only has to be in the folder. */
        bool onlyDownload = false;
    };

    QString keyOf(const Game& game) const { return QString(artworkOf(game).folder) + ':' + game.path; }
    const Artwork& artworkOf(const Game& game) const;
    Request requestFor(const Game& game) const;

    void read(Request request);
    /** Where to download it from, the best first. */
    QStringList addresses(const Request& request, const Artwork& kind);
    void queueDownload(Request request);
    void startDownloads();
    void download(Request request);
    void downloadEnded(const QString& key);
    void tellProgress();
    void show(const QString& key, const QImage& image);

    QString ownFile(const Game& game) const;
    void forget(const Game& game);

    const QString root, ownRoot, listFile;
    const Artwork* artwork = artworks().data();
    QHash<QString, const Artwork*> systemArtworks;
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
