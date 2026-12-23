// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "covers.h"

#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUrl>

#include "catalog/catalog.h"
#include "platform_sdl.h"

namespace app {

namespace {

constexpr int DOWNLOADS_AT_ONCE = 6;
/** Tall enough for the biggest size on a high-density screen, without keeping whole scans in memory. */
constexpr QSize LARGEST(560, 560);

/** As RetroArch looks for them: the name, then without [tags], then without (tags) too. */
QStringList nameVariants(const QString& name) {
    static const QRegularExpression square(R"(\s*\[[^\]]*\])"), round(R"(\s*\([^)]*\))"), forbidden(R"([&*/:`<>?\\|"])");
    const auto exact = name.trimmed();
    auto noSquare = exact;
    noSquare = noSquare.remove(square).trimmed();
    auto noTags = noSquare;
    noTags = noTags.remove(round).trimmed();
    QStringList names;
    for (auto variant : {exact, noSquare, noTags}) {
        variant.replace(forbidden, "_");
        if (!variant.isEmpty() && !names.contains(variant)) names << variant;
    }
    return names;
}

QString encoded(const QString& text) { return QString::fromLatin1(QUrl::toPercentEncoding(text)); }

QImage scaledDown(QImageReader& reader) {
    reader.setAutoTransform(true);
    if (const auto size = reader.size(); size.width() > LARGEST.width() || size.height() > LARGEST.height()) {
        reader.setScaledSize(size.scaled(LARGEST, Qt::KeepAspectRatio));
    }
    return reader.read();
}

} // namespace

Covers::Covers(QString folder, QString ownFolder, QString list, QObject* parent)
        : QObject(parent), root(std::move(folder)), ownRoot(std::move(ownFolder)), listFile(std::move(list)), network(new QNetworkAccessManager(this)) {
    // In KB.
    cache.setMaxCost(200 * 1024);
    readers.setMaxThreadCount(2);
}

Covers::~Covers() {
    readers.clear();
    readers.waitForDone();
}

void Covers::setDownloads(bool on) {
    downloads = on;
    if (on) return retry();
    for (const auto& request : waiting) {
        pending.remove(request.key);
        missing.insert(request.key);
        online.remove(request.key);
    }
    waiting.clear();
    tellProgress();
}

void Covers::setArtwork(const QString& id, const QHash<QString, QString>& own) {
    systemArtworks.clear();
    for (const auto& kind : artworks()) {
        if (id == kind.id) artwork = &kind;
        for (const auto& [system, chosen] : own.asKeyValueRange()) if (chosen == kind.id) systemArtworks[system] = &kind;
    }
    emit ready();
}

const Artwork& Covers::artworkOf(const Game& game) const {
    return systemArtworks.isEmpty() ? *artwork : *systemArtworks.value(QString::fromStdString(game.system->dbName), artwork);
}

QString Covers::ownFile(const Game& game) const {
    return ownRoot + '/' + QString::fromStdString(game.system->folder) + '/' + game.fileName + ".png";
}

bool Covers::hasOwn(const Game& game) const { return QFile::exists(ownFile(game)); }

bool Covers::setOwn(const Game& game, const QString& picture) {
    QImageReader reader(picture);
    // Whatever its name says.
    reader.setDecideFormatFromContent(true);
    const auto image = scaledDown(reader);
    const auto path = ownFile(game);
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile file(path);
    if (image.isNull() || !file.open(QIODevice::WriteOnly) || !image.save(&file, "PNG") || !file.commit()) return false;
    forget(game);
    return true;
}

void Covers::removeOwn(const Game& game) {
    QFile::remove(ownFile(game));
    forget(game);
}

/** Read again the next time it's drawn. */
void Covers::forget(const Game& game) {
    cache.remove(keyOf(game));
    missing.remove(keyOf(game));
    emit ready();
}

void Covers::downloadAll(const std::vector<Game>& games) {
    missing.clear();
    for (const auto& game : games) {
        const auto key = keyOf(game);
        if (cache.contains(key) || pending.contains(key)) continue;
        pending.insert(key);
        auto request = requestFor(game);
        request.onlyDownload = true;
        read(std::move(request));
    }
}

void Covers::retry() {
    missing.clear();
    emit ready();
}

QPixmap Covers::get(const Game& game) {
    const auto key = keyOf(game);
    if (const auto* cached = cache.object(key)) return *cached;
    if (pending.contains(key) || missing.contains(key)) return {};
    pending.insert(key);
    read(requestFor(game));
    return {};
}

Covers::Request Covers::requestFor(const Game& game) const {
    Request request;
    request.kind = &artworkOf(game);
    request.key = keyOf(game);
    request.title = game.usualTitle;
    request.system = game.system->dbName;
    request.folder = root + '/' + QString::fromStdString(game.system->folder) + '/' + request.kind->folder;
    request.own = ownFile(game);
    request.names = nameVariants(game.usualTitle);
    for (const auto& name : nameVariants(game.coverName)) if (!request.names.contains(name)) request.names << name;
    // The database's name first: it's the one libretro uses.
    for (const auto& name : {game.coverName, game.usualTitle}) if (!name.isEmpty() && !request.online.contains(name)) request.online << name;
    return request;
}

QStringList Covers::addresses(const Request& request, const Artwork& kind) {
    QStringList urls;
    const auto add = [&](const std::string& console, const QString& folder, const QString& name) {
        const auto system = QString::fromStdString(console);
        for (const auto& url : {"https://thumbnails.libretro.com/" + encoded(system) + '/' + folder + '/' + encoded(name) + ".png",
                                "https://raw.githubusercontent.com/libretro-thumbnails/" + encoded(QString(system).replace(' ', '_')) +
                                    "/master/" + folder + '/' + encoded(name) + ".png"}) {
            if (!urls.contains(url)) urls << url;
        }
    };
    const auto* info = lemuroid::catalog::findSystemByDbName(request.system);
    // The MAME version used has no folder of its own there.
    const auto system = request.system == "mame2003plus" ? std::string("MAME") : info ? info->libretroFullName : request.system;

    std::call_once(listRead, [this] {
        QFile file(listFile);
        if (!file.open(QIODevice::ReadOnly)) logLine("Names of covers: " + file.errorString().toStdString());
        list = std::make_unique<lemuroid::covers::CoverList>(file.readAll().toStdString());
    });
    std::vector<std::string> names;
    for (const auto& name : request.online) names.push_back(name.toStdString());
    const auto closest = list->find(request.system, names);
    // The list may be older than the server.
    for (const auto& name : request.online) add(system, kind.onlineFolder, nameVariants(name).value(0));
    if (closest) add(closest->system, &kind == artworks().data() ? QString::fromStdString(closest->folder) : kind.onlineFolder, QString::fromStdString(closest->name));
    else for (const auto& name : request.online) for (const auto& variant : nameVariants(name)) add(system, kind.onlineFolder, variant);
    return urls;
}

void Covers::read(Request given) {
    readers.start([this, request = std::move(given)]() mutable {
        QImage image;
        bool there = false;
        QStringList files {request.own};
        for (const auto& name : request.names) for (const auto* extension : {".png", ".jpg"}) files << request.folder + '/' + name + extension;
        for (const auto& file : files) {
            if (there || !QFile::exists(file)) continue;
            if (request.onlyDownload) {
                there = true;
            } else {
                QImageReader reader(file);
                image = scaledDown(reader);
                there = !image.isNull();
            }
        }
        if (!there) request.urls = addresses(request, *request.kind);
        QMetaObject::invokeMethod(this, [this, request = std::move(request), image, there]() mutable {
            if (there && image.isNull()) {
                pending.remove(request.key);
                emit ready();
            } else if (there) show(request.key, image);
            else queueDownload(std::move(request));
        }, Qt::QueuedConnection);
    });
}

void Covers::queueDownload(Request request) {
    if (!downloads && !request.onlyDownload) {
        pending.remove(request.key);
        missing.insert(request.key);
        return;
    }
    online.insert(request.key);
    asked++;
    tellProgress();
    // The last ones asked for are the ones on the screen.
    if (request.onlyDownload) waiting.push_back(std::move(request));
    else waiting.push_front(std::move(request));
    startDownloads();
}

void Covers::startDownloads() {
    while (downloading < DOWNLOADS_AT_ONCE && !waiting.empty()) {
        auto request = std::move(waiting.front());
        waiting.pop_front();
        downloading++;
        download(std::move(request));
    }
}

void Covers::downloadEnded(const QString& key) {
    downloading--;
    online.remove(key);
    tellProgress();
}

void Covers::tellProgress() {
    emit progress(asked - int(online.size()), asked);
    if (online.isEmpty()) asked = 0;
}

void Covers::download(Request request) {
    if (request.urls.isEmpty()) {
        logLine("No cover: " + request.title.toStdString() + " (" + request.system + ")" +
                (request.problem.isEmpty() ? "" : ", " + request.problem.toStdString()));
        pending.remove(request.key);
        missing.insert(request.key);
        downloadEnded(request.key);
        // Its picture no longer says that it's on its way.
        emit ready();
        startDownloads();
        return;
    }
    QNetworkRequest query(QUrl::fromEncoded(request.urls.takeFirst().toLatin1()));
    query.setTransferTimeout(20000);
    auto* reply = network->get(query);
    connect(reply, &QNetworkReply::finished, this, [this, reply, request = std::move(request)]() mutable {
        reply->deleteLater();
        const auto bytes = reply->readAll();
        if (reply->error() != QNetworkReply::NoError && reply->error() != QNetworkReply::ContentNotFoundError) request.problem = reply->errorString();
        // libretro's "links": a small text file with another cover's name instead of a picture.
        if (reply->error() == QNetworkReply::NoError && !bytes.startsWith("\x89PNG") && bytes.size() < 300 && bytes.trimmed().endsWith(".png")) {
            const auto target = QString::fromUtf8(bytes).trimmed();
            const auto url = reply->url().toString(QUrl::FullyEncoded);
            const auto next = url.left(url.lastIndexOf('/') + 1) + encoded(target);
            if (!target.contains('/') && request.links++ < 3) request.urls.prepend(next);
        } else if (QImage image; reply->error() == QNetworkReply::NoError && image.loadFromData(bytes)) {
            QDir().mkpath(request.folder);
            QSaveFile file(request.folder + '/' + request.names.value(0) + ".png");
            if (file.open(QIODevice::WriteOnly)) {
                file.write(bytes);
                file.commit();
            }
            if (image.width() > LARGEST.width() || image.height() > LARGEST.height()) {
                image = image.scaled(LARGEST, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            }
            downloadEnded(request.key);
            show(request.key, image);
            startDownloads();
            return;
        }
        download(std::move(request));
    });
}

void Covers::show(const QString& key, const QImage& image) {
    pending.remove(key);
    cache.insert(key, new QPixmap(QPixmap::fromImage(image)), std::max(1, int(image.sizeInBytes() / 1024)));
    emit ready();
}

} // namespace app
