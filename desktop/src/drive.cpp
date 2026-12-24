// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "drive.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <QTimer>
#include <QTimeZone>
#include <QUrlQuery>

#include <algorithm>
#include <stdexcept>

#include "platform_sdl.h"
#include "saves/coresaves.h"
#include "translate.h"
#include "util/files.h"

#ifndef NEOBANDIT_GOOGLE_CLIENT_ID
#define NEOBANDIT_GOOGLE_CLIENT_ID ""
#define NEOBANDIT_GOOGLE_CLIENT_SECRET ""
#endif

namespace app {

namespace {

constexpr const char* DRIVE_SCOPE = "https://www.googleapis.com/auth/drive.appdata";
// As on Android (SaveSyncManagerImpl.kt): what one writes, the other reads.
constexpr const char* FILE_TYPE = "application/x-binary";
constexpr const char* FOLDER_TYPE = "application/vnd.google-apps.folder";
constexpr const char* PATH_PROPERTY = "localPath";
/** Google's limit for a property's name and value together, in bytes. */
constexpr qsizetype MAX_PROPERTY = 124;
constexpr int TIMEOUT = 20000;

struct SignedOut : std::runtime_error {
    using runtime_error::runtime_error;
};

/** Google doesn't take this file: another one can go well. */
struct Refused : std::runtime_error {
    using runtime_error::runtime_error;
};

QByteArray url64(const QByteArray& bytes) { return bytes.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals); }

QByteArray randomText() {
    QByteArray bytes(32, 0);
    QRandomGenerator::system()->generate(reinterpret_cast<quint32*>(bytes.data()), reinterpret_cast<quint32*>(bytes.data() + bytes.size()));
    return url64(bytes);
}

/** Every value escaped: QUrlQuery leaves "+" as it is, which would arrive as a space. */
QByteArray form(const std::vector<std::pair<const char*, QString>>& values) {
    QByteArray text;
    for (const auto& [name, value] : values) {
        if (!text.isEmpty()) text += '&';
        text += QByteArray(name) + '=' + QUrl::toPercentEncoding(value);
    }
    return text;
}

QUrl address(const QString& page, const std::vector<std::pair<const char*, QString>>& values) {
    return QUrl::fromEncoded(page.toUtf8() + '?' + form(values));
}

QString timeText(qint64 time) { return QDateTime::fromMSecsSinceEpoch(time, QTimeZone::UTC).toString(Qt::ISODateWithMs); }

QByteArray md5Of(const QByteArray& bytes) { return QCryptographicHash::hash(bytes, QCryptographicHash::Md5).toHex(); }

QByteArray read(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) throw std::runtime_error(file.errorString().toStdString());
    const auto bytes = file.readAll();
    if (file.error() != QFile::NoError) throw std::runtime_error(file.errorString().toStdString());
    return bytes;
}

/** Copies that stay on each device, and writes that didn't end. */
bool staysHere(const QString& path) {
    static const QRegularExpression backups(R"(\.(bak|backup)\d+(\.metadata)?$|\.tmp$)");
    return backups.match(path).hasMatch();
}

/** Google's own words for what went wrong, if it said them. */
QString problemOf(const QNetworkReply& reply, const QByteArray& answer) {
    const auto json = QJsonDocument::fromJson(answer).object();
    for (const auto& text : {json["error_description"].toString(), json["error"].toObject()["message"].toString()}) if (!text.isEmpty()) return text;
    return reply.errorString();
}

} // namespace

DriveService DriveService::ours() {
    DriveService service;
    service.clientId = NEOBANDIT_GOOGLE_CLIENT_ID;
    service.clientSecret = NEOBANDIT_GOOGLE_CLIENT_SECRET;
    return service;
}

DriveAction driveAction(const QByteArray& last, const QByteArray& local, const QByteArray& remote, qint64 localTime, qint64 remoteTime) {
    if (local == remote) return DriveAction::Nothing;
    if (!last.isEmpty() && remote == last) return DriveAction::Upload;
    if (!last.isEmpty() && local == last) return DriveAction::Download;
    return remoteTime < localTime ? DriveAction::Upload : DriveAction::Download;
}

bool isSafeDrivePath(const QString& path) {
    if (path.contains('\\') || path.contains(':') || path.contains(QChar(0))) return false;
    const auto parts = path.split('/');
    return std::ranges::none_of(parts, [](const QString& part) { return part.isEmpty() || part == "." || part == ".."; });
}

Drive::Drive(const DataFolder& data, QString file, DriveService service, QObject* parent)
        : QObject(parent), data(data), file(std::move(file)), service(std::move(service)), network(new QNetworkAccessManager(this)) {
    load();
}

Drive::~Drive() {
    stopped = true;
    if (worker) worker->wait();
}

// What's kept

void Drive::load() {
    QFile stored(file);
    if (!stored.open(QIODevice::ReadOnly)) return;
    const auto json = QJsonDocument::fromJson(stored.readAll()).object();
    refreshToken = json["token"].toString();
    email = json["account"].toString();
    synced = QDateTime::fromString(json["lastSync"].toString(), Qt::ISODate);
    const auto files = json["files"].toObject();
    for (auto each = files.begin(); each != files.end(); ++each) {
        const auto values = each->toArray();
        last[each.key()] = {values[0].toString().toLatin1(), values[1].toInteger()};
    }
}

void Drive::save() const {
    QJsonObject files;
    for (const auto& [path, state] : last.asKeyValueRange()) files[path] = QJsonArray {QString::fromLatin1(state.md5), state.time};
    const auto text = QJsonDocument(QJsonObject {{"token", refreshToken}, {"account", email}, {"lastSync", synced.toUTC().toString(Qt::ISODate)}, {"files", files}}).toJson();
    if (!writeFile(file.toStdString(), text.constData(), size_t(text.size()))) return logLine("Google Drive: what was synced couldn't be noted");
    // The token opens the app's folder on Drive.
    QFile::setPermissions(file, QFile::ReadOwner | QFile::WriteOwner);
}

// The account: https://developers.google.com/identity/protocols/oauth2/native-app

void Drive::link(const std::function<bool(const QUrl&)>& openBrowser) {
    if (syncing()) return;
    server = std::make_unique<QTcpServer>();
    // Only this computer can reach it.
    if (!server->listen(QHostAddress::LocalHost)) return endLink(server->errorString());
    // The browser may come once more after the answer, when it isn't [server] any more.
    connect(server.get(), &QTcpServer::newConnection, this, [this, from = server.get()] {
        while (auto* socket = from->nextPendingConnection()) {
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] { readCallback(socket); });
        }
    });
    verifier = randomText();
    state = randomText();
    const auto page = address(service.signIn, {
        {"client_id", service.clientId},
        {"redirect_uri", QString("http://127.0.0.1:%1").arg(server->serverPort())},
        {"response_type", "code"},
        {"scope", QString(DRIVE_SCOPE) + " email"},
        {"code_challenge", QString::fromLatin1(url64(QCryptographicHash::hash(verifier, QCryptographicHash::Sha256)))},
        {"code_challenge_method", "S256"},
        {"state", QString::fromLatin1(state)},
    });
    if (!openBrowser(page)) endLink(tl("The browser couldn't be opened."));
}

void Drive::cancelLink() { server.reset(); }

void Drive::endLink(const QString& problem) {
    // It may be one of its connections that called.
    if (server) server.release()->deleteLater();
    if (!problem.isEmpty()) logLine("Google Drive: " + problem.toStdString());
    emit linkEnded(problem);
}

/** The browser comes back with Google's answer. */
void Drive::readCallback(QTcpSocket* socket) {
    if (!server || !socket->canReadLine()) return;
    const auto request = socket->readLine().split(' ');
    const QUrlQuery query(QUrl::fromEncoded(request.value(1)));
    // It also asks for the page's icon, and another program may ask for anything.
    const bool ours = query.queryItemValue("state").toLatin1() == state;
    const auto code = query.queryItemValue("code", QUrl::FullyDecoded);
    const auto page = !ours ? QByteArray() : QByteArray("<!doctype html><meta charset=utf-8><title>NeoBandit</title><body dir=auto style='font:18px sans-serif;text-align:center;margin-top:20vh'>") +
                      (tl(code.isEmpty() ? "Google Drive wasn't linked." : "Done.") + ' ' + tl("You can close this page and go back to NeoBandit.")).toUtf8();
    socket->write((ours ? "HTTP/1.1 200 OK" : "HTTP/1.1 404 Not Found") + QByteArray("\r\nContent-Type: text/html\r\nConnection: close\r\nContent-Length: ") +
                  QByteArray::number(page.size()) + "\r\n\r\n" + page);
    socket->disconnectFromHost();
    if (!ours) return;
    if (code.isEmpty()) return endLink(tl("Google didn't give access: %1").arg(query.queryItemValue("error")));

    const auto redirect = QString("http://127.0.0.1:%1").arg(server->serverPort());
    server->close();
    QNetworkRequest exchange {QUrl(service.token)};
    exchange.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
    exchange.setTransferTimeout(TIMEOUT);
    auto* reply = network->post(exchange, form({{"client_id", service.clientId}, {"client_secret", service.clientSecret}, {"code", code},
                                                {"code_verifier", QString::fromLatin1(verifier)}, {"grant_type", "authorization_code"}, {"redirect_uri", redirect}}));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        // Cancelled meanwhile.
        if (!server) return;
        const auto answer = reply->readAll();
        const auto json = QJsonDocument::fromJson(answer).object();
        if (json["refresh_token"].toString().isEmpty()) return endLink(problemOf(*reply, answer));
        // Google lets the user untick it.
        if (!json["scope"].toString().split(' ').contains(DRIVE_SCOPE)) {
            return endLink(tl("NeoBandit needs the permission to keep its own data in your Google Drive: tick it on Google's page."));
        }
        const auto token = json["refresh_token"].toString();
        accessToken = json["access_token"].toString();
        accessEnds = QDateTime::currentDateTime().addSecs(json["expires_in"].toInt());
        QNetworkRequest who {QUrl(service.user)};
        who.setRawHeader("Authorization", "Bearer " + accessToken.toUtf8());
        who.setTransferTimeout(TIMEOUT);
        auto* user = network->get(who);
        connect(user, &QNetworkReply::finished, this, [this, user, token] {
            user->deleteLater();
            if (!server) return;
            // Only to show it. With another account nothing of what was synced counts.
            const auto name = QJsonDocument::fromJson(user->readAll()).object()["email"].toString();
            if (name != email || name.isEmpty()) last.clear();
            folderIds.clear();
            email = name;
            refreshToken = token;
            save();
            emit changed();
            endLink({});
        });
    });
}

void Drive::unlink() {
    if (syncing()) return;
    refreshToken.clear();
    accessToken.clear();
    email.clear();
    last.clear();
    folderIds.clear();
    synced = {};
    QFile::remove(file);
    emit changed();
}

// Syncing

void Drive::sync(const DriveScope& scope) {
    if (syncing() || !linked()) return;
    stopped = false;
    const auto result = std::make_shared<DriveResult>();
    worker.reset(QThread::create([this, scope, result] { *result = run(scope); }));
    worker->setObjectName("Google Drive");
    connect(worker.get(), &QThread::finished, this, [this, result, whole = scope.onlySystem.isEmpty()] {
        worker->wait();
        worker.release()->deleteLater();
        result->stopped = stopped;
        if (whole && !stopped && result->problem.isEmpty()) synced = QDateTime::currentDateTime();
        // Signed in again, it goes on where it was.
        if (result->signedOut) refreshToken.clear();
        save();
        logLine("Google Drive: " + std::to_string(result->uploaded) + " sent, " + std::to_string(result->downloaded) + " received, " +
                std::to_string(result->failed) + " failed" + (result->problem.isEmpty() ? "" : ", " + result->problem.toStdString()));
        emit changed();
        emit finished(*result);
    });
    worker->start();
}

DriveResult Drive::run(const DriveScope& scope) {
    DriveResult result;
    QNetworkAccessManager network;
    const auto in = [&](const char* name) { return QString::fromStdString(data.root()) + '/' + name; };
    const auto startsWithOne = [](const QString& path, const QStringList& folders) {
        return std::ranges::any_of(folders, [&](const QString& folder) { return path.startsWith(folder + '/'); });
    };
    const auto ofSystem = [&](const QString& path) { return scope.onlySystem.isEmpty() || path.startsWith(scope.onlySystem + '/'); };
    const auto coreFolders = QStringList {"cores", QString::fromLatin1(lemuroid::coresaves::BACKUP_FOLDER)};
    std::vector<Folder> folders {
        // The cores' own are apart on Android; and it leaves its copy of them here.
        {"saves", in("saves"), [&](const QString& path, qint64) {
            return !startsWithOne(path, coreFolders) && ofSystem(path);
        }},
        {"core-saves", in("saves/cores"), [](const QString& path, qint64 size) { return lemuroid::coresaves::isCoreSave(path.toStdString(), size); }},
    };
    if (!scope.states.isEmpty()) {
        folders.push_back({"states", in("states"), [&](const QString& path, qint64) { return startsWithOne(path, scope.states) && ofSystem(path); }});
        folders.push_back({"state-previews", in("state-previews"), [&](const QString& path, qint64) { return startsWithOne(path, scope.previews); }});
    }
    // They may have been deleted with the rest, from Google's page.
    if (scope.onlySystem.isEmpty()) folderIds.clear();
    try {
        for (const auto& folder : folders) if (!stopped) syncFolder(network, folder, result);
    } catch (const SignedOut& problem) {
        result.signedOut = true;
        result.problem = QString::fromUtf8(problem.what());
    } catch (const std::exception& problem) {
        if (!stopped) result.problem = QString::fromUtf8(problem.what());
    }
    return result;
}

void Drive::syncFolder(QNetworkAccessManager& network, const Folder& folder, DriveResult& result) {
    auto& id = folderIds[folder.name];
    if (id.isEmpty()) id = folderId(network, folder.name);
    const auto remote = remoteFiles(network, id);
    const auto local = localFiles(folder);
    QStringList paths = local.keys();
    for (const auto& path : remote.keys()) {
        if (!local.contains(path) && isSafeDrivePath(path) && !staysHere(path) && folder.includes(path, remote[path].size)) paths << path;
    }
    paths.sort();

    const auto upload = [&](const QString& path, const QByteArray& bytes, qint64 time, const QString& existing) {
        QJsonObject about {{"modifiedTime", timeText(time)}};
        if (existing.isEmpty()) {
            about["name"] = path;
            about["parents"] = QJsonArray {id};
            about["mimeType"] = FILE_TYPE;
            // NeoBandit 1.1.4 only knows this one. A long path is only in the name.
            if (qstrlen(PATH_PROPERTY) + path.toUtf8().size() <= MAX_PROPERTY) about["appProperties"] = QJsonObject {{PATH_PROPERTY, path}};
        }
        const auto boundary = "neobandit-" + randomText();
        const auto body = "--" + boundary + "\r\nContent-Type: application/json; charset=UTF-8\r\n\r\n" + QJsonDocument(about).toJson(QJsonDocument::Compact) +
                          "\r\n--" + boundary + "\r\nContent-Type: " + FILE_TYPE + "\r\n\r\n" + bytes + "\r\n--" + boundary + "--\r\n";
        ask(network, existing.isEmpty() ? "POST" : "PATCH", address(existing.isEmpty() ? service.upload : service.upload + '/' + existing,
            {{"uploadType", "multipart"}, {"fields", "id"}}), body, "multipart/related; boundary=" + boundary);
        result.uploaded++;
    };
    const auto get = [&](const Remote& from) {
        auto bytes = ask(network, "GET", address(service.files + '/' + from.id, {{"alt", "media"}}));
        if (md5Of(bytes) != from.md5) throw std::runtime_error("it arrived damaged");
        return bytes;
    };
    // Changed on both sides: the one that loses can still be brought back, as with imported saves.
    const auto keep = [&](const QString& path, const QByteArray& bytes) {
        const auto name = (folder.path + '/' + path).toStdString() + ".backup";
        int number = 1;
        while (lemuroid::files::exists(name + std::to_string(number))) number++;
        if (!writeFile(name + std::to_string(number), bytes.constData(), size_t(bytes.size()))) throw std::runtime_error("no copy could be kept");
    };
    const auto download = [&](const QString& path, const Remote& from) {
        const auto bytes = get(from);
        const auto to = (folder.path + '/' + path).toStdString();
        QDir().mkpath(QFileInfo(QString::fromStdString(to)).path());
        if (!writeFile(to, bytes.constData(), size_t(bytes.size()))) throw std::runtime_error("it couldn't be written");
        lemuroid::files::setModifiedTimeMs(to, from.time);
        last[folder.name + '/' + path] = {from.md5, QFileInfo(QString::fromStdString(to)).lastModified().toMSecsSinceEpoch()};
        result.downloaded++;
    };

    int done = 0, failedInARow = 0;
    for (const auto& path : paths) {
        if (stopped) return;
        emit progress(done++, int(paths.size()));
        const auto key = folder.name + '/' + path;
        const auto here = local.constFind(path);
        const auto there = remote.constFind(path);
        try {
            if (here == local.constEnd()) {
                if (there->size > 0) download(path, *there);
                failedInARow = 0;
                continue;
            }
            const auto before = last.value(key);
            QByteArray bytes, md5 = before.md5;
            if (md5.isEmpty() || before.time != here->time) {
                bytes = read(here->path);
                md5 = md5Of(bytes);
            }
            const auto action = there == remote.constEnd() ? DriveAction::Upload : driveAction(before.md5, md5, there->md5, here->time, there->time);
            if (action == DriveAction::Download) {
                // An empty one is no save.
                if (there->size == 0) continue;
                if (md5 != before.md5) keep(path, bytes);
                download(path, *there);
                failedInARow = 0;
                continue;
            }
            if (action == DriveAction::Upload) {
                if (bytes.isEmpty()) bytes = read(here->path);
                if (there != remote.constEnd() && there->md5 != before.md5 && there->size > 0) keep(path, get(*there));
                upload(path, bytes, here->time, there == remote.constEnd() ? QString() : there->id);
                md5 = md5Of(bytes);
                failedInARow = 0;
            }
            last[key] = {md5, here->time};
        } catch (const SignedOut&) {
            throw;
        } catch (const Refused& problem) {
            logLine("Google Drive: " + key.toStdString() + ": " + problem.what());
            result.failed++;
        } catch (const std::exception& problem) {
            if (stopped) return;
            logLine("Google Drive: " + key.toStdString() + ": " + problem.what());
            // No connection, or Google asks to wait: the rest would fail too.
            result.failed++;
            if (++failedInARow == 3) throw;
        }
    }
}

QHash<QString, Drive::Local> Drive::localFiles(const Folder& folder) {
    QHash<QString, Local> files;
    QDirIterator walk(folder.path, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (walk.hasNext()) {
        const auto info = walk.nextFileInfo();
        const auto path = info.filePath().mid(folder.path.size() + 1);
        if (info.size() == 0 || staysHere(path) || !folder.includes(path, info.size())) continue;
        files[path] = {info.filePath(), info.lastModified().toMSecsSinceEpoch(), info.size()};
    }
    return files;
}

QString Drive::folderId(QNetworkAccessManager& network, const QString& name) {
    const auto found = QJsonDocument::fromJson(ask(network, "GET", address(service.files, {{"spaces", "appDataFolder"},
        {"q", "name = '" + name + "' and mimeType = '" + FOLDER_TYPE + "' and trashed = false"}, {"orderBy", "createdTime"}, {"fields", "files(id)"}}))).object()["files"].toArray();
    if (!found.isEmpty()) return found[0].toObject()["id"].toString();
    const auto made = ask(network, "POST", address(service.files, {{"fields", "id"}}),
                          QJsonDocument(QJsonObject {{"name", name}, {"parents", QJsonArray {"appDataFolder"}}, {"mimeType", FOLDER_TYPE}}).toJson(QJsonDocument::Compact), "application/json");
    const auto id = QJsonDocument::fromJson(made).object()["id"].toString();
    if (id.isEmpty()) throw std::runtime_error(tls("Google Drive's answer wasn't understood."));
    return id;
}

QHash<QString, Drive::Remote> Drive::remoteFiles(QNetworkAccessManager& network, const QString& folder) {
    QHash<QString, Remote> files;
    QString page;
    do {
        std::vector<std::pair<const char*, QString>> values {{"spaces", "appDataFolder"}, {"pageSize", "500"},
            {"q", "'" + folder + "' in parents and trashed = false and mimeType = '" + FILE_TYPE + "'"},
            {"fields", "nextPageToken, files(id, name, size, appProperties, modifiedTime, md5Checksum)"}};
        if (!page.isEmpty()) values.emplace_back("pageToken", page);
        const auto json = QJsonDocument::fromJson(ask(network, "GET", address(service.files, values))).object();
        // Else every save here would look new.
        if (!json.contains("files")) throw std::runtime_error(tls("Google Drive's answer wasn't understood."));
        for (const auto& value : json["files"].toArray()) {
            const auto each = value.toObject();
            const auto path = each["appProperties"].toObject()[PATH_PROPERTY].toString(each["name"].toString());
            const Remote one {each["id"].toString(), each["md5Checksum"].toString().toLatin1(),
                              QDateTime::fromString(each["modifiedTime"].toString(), Qt::ISODateWithMs).toMSecsSinceEpoch(), each["size"].toString().toLongLong()};
            // Two devices can leave two copies of one save: the newest counts.
            if (!path.isEmpty() && (!files.contains(path) || files[path].time < one.time)) files[path] = one;
        }
        page = json["nextPageToken"].toString();
    } while (!page.isEmpty() && !stopped);
    return files;
}

void Drive::refresh(QNetworkAccessManager& network) {
    accessToken.clear();
    const auto body = form({{"client_id", service.clientId}, {"client_secret", service.clientSecret}, {"refresh_token", refreshToken}, {"grant_type", "refresh_token"}});
    const auto json = QJsonDocument::fromJson(ask(network, "POST", QUrl(service.token), body, "application/x-www-form-urlencoded")).object();
    accessToken = json["access_token"].toString();
    if (accessToken.isEmpty()) throw std::runtime_error(tls("Google's answer wasn't understood."));
    accessEnds = QDateTime::currentDateTime().addSecs(json["expires_in"].toInt());
}

QByteArray Drive::ask(QNetworkAccessManager& network, const QByteArray& verb, const QUrl& url, const QByteArray& body, const QByteArray& type) {
    const bool forToken = url == QUrl(service.token);
    if (!forToken && (accessToken.isEmpty() || QDateTime::currentDateTime().secsTo(accessEnds) < 60)) refresh(network);
    for (bool again = false;; again = true) {
        QNetworkRequest request(url);
        if (!type.isEmpty()) request.setHeader(QNetworkRequest::ContentTypeHeader, type);
        if (!forToken) request.setRawHeader("Authorization", "Bearer " + accessToken.toUtf8());
        // Without anything arriving or leaving.
        request.setTransferTimeout(TIMEOUT);
        const std::unique_ptr<QNetworkReply> reply(network.sendCustomRequest(request, verb, body));
        QEventLoop loop;
        QTimer watch;
        connect(reply.get(), &QNetworkReply::finished, &loop, &QEventLoop::quit);
        connect(&watch, &QTimer::timeout, reply.get(), [this, &reply] { if (stopped) reply->abort(); });
        watch.start(100);
        if (!reply->isFinished()) loop.exec();
        const auto answer = reply->readAll();
        if (reply->error() == QNetworkReply::NoError) return answer;
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (forToken && QJsonDocument::fromJson(answer).object()["error"].toString() == "invalid_grant") throw SignedOut(tls("Google asks you to link your account again."));
        // The token was taken back early.
        if (status == 401 && !forToken && !again) {
            refresh(network);
            continue;
        }
        const auto problem = problemOf(*reply, answer).toStdString();
        if (!forToken && (status == 400 || status == 404)) throw Refused(problem);
        throw std::runtime_error(problem);
    }
}

} // namespace app
