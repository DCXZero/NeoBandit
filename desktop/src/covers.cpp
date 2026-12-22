// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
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

Covers::Covers(QString folder, QString list, QObject* parent)
        : QObject(parent), root(std::move(folder)), listFile(std::move(list)), network(new QNetworkAccessManager(this)) {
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

void Covers::retry() {
    missing.clear();
    emit ready();
}

QPixmap Covers::get(const Game& game) {
    if (const auto* cached = cache.object(game.path)) return *cached;
    if (pending.contains(game.path) || missing.contains(game.path)) return {};
    pending.insert(game.path);

    Request request;
    request.key = game.path;
    request.title = game.title;
    request.system = game.system->dbName;
    request.folder = root + '/' + QString::fromStdString(game.system->folder) + "/boxarts";
    request.names = nameVariants(game.title);
    for (const auto& name : nameVariants(game.coverName)) if (!request.names.contains(name)) request.names << name;
    // The database's name first: it's the one libretro uses.
    for (const auto& name : {game.coverName, game.title}) if (!name.isEmpty() && !request.online.contains(name)) request.online << name;
    read(std::move(request));
    return {};
}

QStringList Covers::addresses(const Request& request) {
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
    for (const auto& name : request.online) add(system, "Named_Boxarts", nameVariants(name).value(0));
    if (closest) add(closest->system, QString::fromStdString(closest->folder), QString::fromStdString(closest->name));
    else for (const auto& name : request.online) for (const auto& variant : nameVariants(name)) add(system, "Named_Boxarts", variant);
    return urls;
}

void Covers::read(Request given) {
    readers.start([this, request = std::move(given)]() mutable {
        QImage image;
        for (const auto& name : request.names) {
            for (const auto* extension : {".png", ".jpg"}) {
                QImageReader reader(request.folder + '/' + name + extension);
                if (image.isNull() && QFile::exists(reader.fileName())) image = scaledDown(reader);
            }
        }
        if (image.isNull()) request.urls = addresses(request);
        QMetaObject::invokeMethod(this, [this, request = std::move(request), image]() mutable {
            if (!image.isNull()) show(request.key, image);
            else queueDownload(std::move(request));
        }, Qt::QueuedConnection);
    });
}

void Covers::queueDownload(Request request) {
    if (!downloads) {
        pending.remove(request.key);
        missing.insert(request.key);
        return;
    }
    online.insert(request.key);
    asked++;
    tellProgress();
    // The last ones asked for are the ones on the screen.
    waiting.push_front(std::move(request));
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
