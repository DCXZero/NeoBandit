// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "doctest.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrlQuery>

#include "drive.h"
#include "util/files.h"

namespace {

using app::DriveAction;

/** As much of Google as the app uses. */
struct FakeGoogle : QTcpServer {
    struct File {
        QString id, name, parent, path, type;
        QByteArray bytes;
        QString time;
    };
    std::vector<File> files;
    QByteArray challenge;
    QString scope = "https://www.googleapis.com/auth/drive.appdata email";
    bool revoked = false, damaged = false;
    int tokens = 0, refuseOnce = 0, pageSize = 2, ids = 0;

    FakeGoogle() {
        REQUIRE(listen(QHostAddress::LocalHost));
        connect(this, &QTcpServer::newConnection, this, [this] {
            auto* socket = nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
                auto all = socket->property("all").toByteArray() + socket->readAll();
                for (;;) {
                    const auto head = all.indexOf("\r\n\r\n");
                    if (head < 0) break;
                    qsizetype length = 0;
                    QByteArray bearer, type;
                    for (const auto& line : all.left(head).split('\n')) {
                        const auto name = line.left(line.indexOf(':')).toLower(), value = line.mid(line.indexOf(':') + 1).trimmed();
                        if (name == "content-length") length = value.toLongLong();
                        if (name == "authorization") bearer = value;
                        if (name == "content-type") type = value;
                    }
                    if (all.size() < head + 4 + length) break;
                    const auto first = all.left(all.indexOf("\r\n")).split(' ');
                    const auto [status, answer] = reply(first[0], QUrl::fromEncoded(first[1]), all.mid(head + 4, length), bearer, type);
                    socket->write("HTTP/1.1 " + QByteArray::number(status) + " X\r\nContent-Length: " + QByteArray::number(answer.size()) + "\r\n\r\n" + answer);
                    all = all.mid(head + 4 + length);
                }
                socket->setProperty("all", all);
            });
        });
    }

    app::DriveService service() const {
        const auto at = QString("http://127.0.0.1:%1").arg(serverPort());
        return {"id", "secret+&", at + "/auth", at + "/token", at + "/user", at + "/files", at + "/upload"};
    }

    static bool fits(const QString& path) { return 9 + path.toUtf8().size() <= 124; }

    File* find(const QString& path) {
        for (auto& file : files) if (file.path == path) return &file;
        return nullptr;
    }

    void put(const QString& folder, const QString& path, const QByteArray& bytes, const QString& time) {
        QString parent;
        for (const auto& file : files) if (file.name == folder) parent = file.id;
        if (parent.isEmpty()) {
            parent = QString("f%1").arg(++ids);
            files.push_back({parent, folder, "appDataFolder", {}, "application/vnd.google-apps.folder", {}, {}});
        }
        files.push_back({QString("f%1").arg(++ids), path.section('/', -1), parent, path, "application/x-binary", bytes, time});
    }

    std::pair<int, QByteArray> reply(const QByteArray& verb, const QUrl& url, const QByteArray& body, const QByteArray& bearer, const QByteArray& type) {
        const QUrlQuery query(url);
        const auto value = [&](const char* name) { return query.queryItemValue(name, QUrl::FullyDecoded); };
        const auto json = [](const QJsonObject& object) { return std::pair(200, QJsonDocument(object).toJson()); };
        if (url.path() == "/token") {
            const QUrlQuery form(QString::fromUtf8(body));
            CHECK(form.queryItemValue("client_secret", QUrl::FullyDecoded) == "secret+&");
            if (revoked) return {400, R"({"error": "invalid_grant", "error_description": "Token has been revoked."})"};
            QJsonObject token {{"access_token", QString("access%1").arg(++tokens)}, {"expires_in", 3600}, {"scope", scope}};
            if (form.queryItemValue("grant_type") == "authorization_code") {
                const auto verifier = form.queryItemValue("code_verifier").toLatin1();
                CHECK(QCryptographicHash::hash(verifier, QCryptographicHash::Sha256).toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals) == challenge);
                CHECK(form.queryItemValue("code", QUrl::FullyDecoded) == "the/code");
                token["refresh_token"] = "refresh";
            } else {
                CHECK(form.queryItemValue("refresh_token") == "refresh");
            }
            return json(token);
        }
        if (refuseOnce > 0 && refuseOnce-- > 0) return {401, "{}"};
        if (bearer != "Bearer access" + QByteArray::number(tokens)) return {401, "{}"};
        if (url.path() == "/user") return json({{"email", "someone@example.com"}});
        if (url.path() == "/files" && verb == "GET") {
            const auto q = value("q");
            QJsonArray found;
            for (const auto& file : files) {
                if (!q.contains("mimeType = '" + file.type + "'")) continue;
                if (!q.contains("name = '" + file.name + "'") && !q.contains("'" + file.parent + "' in parents")) continue;
                QJsonObject one {{"id", file.id}, {"name", file.name}, {"size", QString::number(file.bytes.size())}, {"modifiedTime", file.time},
                                 {"md5Checksum", QString::fromLatin1(QCryptographicHash::hash(file.bytes, QCryptographicHash::Md5).toHex())}};
                if (fits(file.path)) one["appProperties"] = QJsonObject {{"localPath", file.path}};
                found << one;
            }
            const int from = value("pageToken").toInt();
            QJsonArray page;
            for (int i = from; i < std::min(int(found.size()), from + pageSize); i++) page << found[i];
            QJsonObject answer {{"files", page}};
            if (from + pageSize < found.size()) answer["nextPageToken"] = QString::number(from + pageSize);
            return json(answer);
        }
        if (url.path() == "/files" && verb == "POST") {
            const auto about = QJsonDocument::fromJson(body).object();
            files.push_back({QString("f%1").arg(++ids), about["name"].toString(), about["parents"][0].toString(), {}, about["mimeType"].toString(), {}, {}});
            return json({{"id", files.back().id}});
        }
        if (url.path().startsWith("/upload")) {
            const auto boundary = "--" + type.mid(type.indexOf("boundary=") + 9);
            const auto second = body.indexOf(boundary, 1);
            const auto aboutStart = body.indexOf("\r\n\r\n") + 4, bytesStart = body.indexOf("\r\n\r\n", second) + 4;
            const auto about = QJsonDocument::fromJson(body.mid(aboutStart, second - 2 - aboutStart)).object();
            const auto bytes = body.mid(bytesStart, body.lastIndexOf("\r\n" + boundary + "--") - bytesStart);
            const auto name = about["name"].toString(), path = about["appProperties"]["localPath"].toString(name);
            if (about.contains("appProperties") && !fits(path)) return {400, R"({"error": {"message": "Properties and app properties are limited to 124 bytes"}})"};
            if (name.contains("refused")) return {400, R"({"error": {"message": "No"}})"};
            if (verb == "POST") files.push_back({QString("f%1").arg(++ids), name, about["parents"][0].toString(), path, about["mimeType"].toString(), {}, {}});
            auto* file = &files.back();
            if (verb == "PATCH") for (auto& each : files) if (each.id == url.path().section('/', -1)) file = &each;
            file->bytes = bytes;
            file->time = about["modifiedTime"].toString();
            return json({{"id", file->id}});
        }
        for (const auto& file : files) if (url.path() == "/files/" + file.id) return {200, damaged ? "damaged" : file.bytes};
        return {404, R"({"error": {"message": "File not found"}})"};
    }
};

struct Device {
    QTemporaryDir folder;
    app::DataFolder data {folder.path().toStdString(), folder.path().toStdString()};
    std::unique_ptr<app::Drive> drive;

    explicit Device(const FakeGoogle& google) { open(google); }
    void open(const FakeGoogle& google) { drive = std::make_unique<app::Drive>(data, folder.path() + "/drive.json", google.service()); }

    void write(const QString& path, const QByteArray& bytes, const QString& time) {
        const auto full = folder.path() + '/' + path;
        QDir().mkpath(QFileInfo(full).path());
        QFile file(full);
        REQUIRE(file.open(QIODevice::WriteOnly));
        file.write(bytes);
        file.close();
        lemuroid::files::setModifiedTimeMs(full.toStdString(), QDateTime::fromString(time, Qt::ISODate).toMSecsSinceEpoch());
    }
    QByteArray read(const QString& path) const {
        QFile file(folder.path() + '/' + path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("none");
    }
};

/** Until the signal comes, or 10 seconds. */
template <class Signal>
void waitFor(app::Drive& drive, Signal signal, const std::function<void()>& start) {
    QEventLoop loop;
    bool came = false;
    QObject::connect(&drive, signal, &loop, [&] { came = true; loop.quit(); });
    QTimer::singleShot(10000, &loop, &QEventLoop::quit);
    start();
    if (!came) loop.exec();
    CHECK(came);
}

/** As the browser: Google's page, with this answer. */
QString link(FakeGoogle& google, app::Drive& drive, const QString& answer = "code=the%2Fcode", bool rightState = true) {
    QNetworkAccessManager browser;
    QString problem = "never ended";
    QObject::connect(&drive, &app::Drive::linkEnded, &browser, [&](const QString& text) { problem = text; });
    waitFor(drive, &app::Drive::linkEnded, [&] {
        drive.link([&](const QUrl& page) {
            const QUrlQuery query(page);
            google.challenge = query.queryItemValue("code_challenge").toLatin1();
            CHECK(query.queryItemValue("scope", QUrl::FullyDecoded) == "https://www.googleapis.com/auth/drive.appdata email");
            const auto back = query.queryItemValue("redirect_uri", QUrl::FullyDecoded);
            // Others may ask first.
            browser.get(QNetworkRequest(QUrl(back + "/favicon.ico")));
            browser.get(QNetworkRequest(QUrl(back + "/?state=wrong&code=stolen")));
            if (rightState) browser.get(QNetworkRequest(QUrl::fromEncoded((back + "/?state=" + query.queryItemValue("state") + "&" + answer).toUtf8())));
            return true;
        });
    });
    return problem;
}

app::DriveResult sync(app::Drive& drive, const app::DriveScope& scope = {}) {
    app::DriveResult result;
    QObject context;
    QObject::connect(&drive, &app::Drive::finished, &context, [&](const app::DriveResult& now) { result = now; });
    waitFor(drive, &app::Drive::finished, [&] { drive.sync(scope); });
    return result;
}

struct Application {
    int count = 1;
    char name[6] = "tests";
    char* names[2] = {name, nullptr};
    QCoreApplication app {count, names};
};

} // namespace

TEST_CASE("drive: which copy goes over the other") {
    CHECK(app::driveAction("a", "a", "a", 1, 2) == DriveAction::Nothing);
    CHECK(app::driveAction("", "a", "a", 1, 2) == DriveAction::Nothing);
    // Whatever their dates say: a clock may be wrong.
    CHECK(app::driveAction("a", "b", "a", 1, 2) == DriveAction::Upload);
    CHECK(app::driveAction("a", "a", "b", 2, 1) == DriveAction::Download);
    CHECK(app::driveAction("a", "b", "c", 1, 2) == DriveAction::Download);
    CHECK(app::driveAction("a", "b", "c", 2, 1) == DriveAction::Upload);
    CHECK(app::driveAction("", "b", "c", 2, 1) == DriveAction::Upload);
}

TEST_CASE("drive: paths that leave their folder") {
    CHECK(app::isSafeDrivePath("gba/Game (USA).srm"));
    CHECK(app::isSafeDrivePath("psp/..Game/a..b"));
    for (const auto* path : {"../a", "gba/../../a", "/etc/a", "gba//a", "C:/a", "gba\\..\\a", "gba/a:b", "gba/.", ""}) CHECK_FALSE(app::isSafeDrivePath(path));
}

TEST_CASE("drive: linking and syncing two devices") {
    const Application application;
    FakeGoogle google;
    Device pc(google);

    SUBCASE("the user says no, or not to everything") {
        CHECK(link(google, *pc.drive, "error=access_denied").contains("access_denied"));
        CHECK_FALSE(pc.drive->linked());
        google.scope = "email";
        CHECK(link(google, *pc.drive).contains("tick"));
        CHECK_FALSE(pc.drive->linked());
    }
    SUBCASE("both ways") {
        CHECK(link(google, *pc.drive) == "");
        CHECK(pc.drive->account() == "someone@example.com");
        // Kept for the next time.
        pc.open(google);
        REQUIRE(pc.drive->linked());

        google.put("saves", "gba/Phone.srm", "from the phone", "2026-05-01T10:00:00.000Z");
        google.put("saves", "gba/../../evil.srm", "no", "2026-05-01T10:00:00.000Z");
        google.put("saves", "gba/Empty.srm", "", "2026-05-01T10:00:00.000Z");
        google.put("saves", "gba/Both.srm", "older, phone", "2026-05-01T10:00:00.000Z");
        google.put("states", "gba/Phone.state", "state", "2026-05-01T10:00:00.000Z");
        pc.write("saves/gba/Both.srm", "newer, pc", "2026-06-01T10:00:00Z");
        pc.write("saves/snes/Año + 1 (é).srm", QByteArray("\0\r\n--x\r\n", 8), "2026-06-01T10:00:00Z");
        pc.write("saves/snes/Copy.srm.bak1", "copy", "2026-06-01T10:00:00Z");
        pc.write("saves/cores/PSP/SAVEDATA/ULUS1/DATA.BIN", "psp", "2026-06-01T10:00:00Z");
        auto result = sync(*pc.drive);
        CHECK(result.problem == "");
        CHECK(result.failed == 0);
        CHECK(result.downloaded == 1);
        CHECK(result.uploaded == 3);
        CHECK(pc.read("saves/gba/Phone.srm") == "from the phone");
        CHECK(lemuroid::files::modifiedTimeMs((pc.folder.path() + "/saves/gba/Phone.srm").toStdString()) == QDateTime::fromString("2026-05-01T10:00:00Z", Qt::ISODate).toMSecsSinceEpoch());
        CHECK(pc.read("states/gba/Phone.state") == "none");
        CHECK(pc.read("saves/gba/Both.srm.backup1") == "older, phone");
        REQUIRE(google.find("gba/Both.srm"));
        CHECK(google.find("gba/Both.srm")->bytes == "newer, pc");
        CHECK(google.find("gba/Both.srm")->time == "2026-06-01T10:00:00.000Z");
        REQUIRE(google.find("snes/Año + 1 (é).srm"));
        CHECK(google.find("snes/Año + 1 (é).srm")->bytes == QByteArray("\0\r\n--x\r\n", 8));
        CHECK(google.find("PSP/SAVEDATA/ULUS1/DATA.BIN"));
        CHECK(pc.drive->lastSync().isValid());

        // Nothing new, also after starting again.
        pc.open(google);
        result = sync(*pc.drive);
        CHECK(result.uploaded + result.downloaded + result.failed == 0);

        // Another device, which plays and sends it, even with its clock behind.
        Device other(google);
        CHECK(link(google, *other.drive) == "");
        CHECK(sync(*other.drive).downloaded == 4);
        other.write("saves/gba/Phone.srm", "from the other", "2020-01-01T10:00:00Z");
        CHECK(sync(*other.drive).uploaded == 1);
        CHECK(sync(*pc.drive).downloaded == 1);
        CHECK(pc.read("saves/gba/Phone.srm") == "from the other");
        CHECK(pc.read("saves/gba/Phone.srm.backup1") == "none");

        // Played on both.
        other.write("saves/gba/Both.srm", "other's", "2026-08-01T10:00:00Z");
        CHECK(sync(*other.drive).uploaded == 1);
        pc.write("saves/gba/Both.srm", "pc's", "2026-07-01T10:00:00Z");
        CHECK(sync(*pc.drive).downloaded == 1);
        CHECK(pc.read("saves/gba/Both.srm") == "other's");
        CHECK(pc.read("saves/gba/Both.srm.backup2") == "pc's");
        CHECK(pc.read("saves/gba/Both.srm.backup1") == "older, phone");

        // One system's, and states only when asked for.
        pc.write("saves/gba/One.srm", "1", "2026-08-01T10:00:00Z");
        pc.write("saves/nes/Two.srm", "2", "2026-08-01T10:00:00Z");
        result = sync(*pc.drive, {{"gba"}, {"mGBA"}, "gba"});
        CHECK(result.uploaded == 1);
        CHECK(result.downloaded == 1);
        CHECK(pc.read("states/gba/Phone.state") == "state");

        // Names too long for Google's property; and what Google refuses doesn't stop the rest.
        const auto longName = "saves/gba/" + QString("Pokémon ").repeated(16) + ".srm";
        pc.write(longName, "long", "2026-08-01T10:00:00Z");
        for (int i = 0; i < 4; i++) pc.write(QString("saves/gba/A refused %1.srm").arg(i), "no", "2026-08-01T10:00:00Z");
        result = sync(*pc.drive, {{}, {}, "gba"});
        CHECK(result.failed == 4);
        CHECK(result.uploaded == 1);
        CHECK(result.problem == "");
        for (int i = 0; i < 4; i++) QFile::remove(pc.folder.path() + QString("/saves/gba/A refused %1.srm").arg(i));
        CHECK(sync(*pc.drive, {{}, {}, "gba"}).uploaded == 0);
        CHECK(sync(*other.drive, {{}, {}, "gba"}).downloaded == 2);
        CHECK(other.read(longName) == "long");

        // The token ends early.
        google.refuseOnce = 1;
        CHECK(sync(*pc.drive).uploaded == 1);
        // A download that broke doesn't touch the save.
        google.find("gba/One.srm")->bytes = "one more";
        google.damaged = true;
        CHECK(sync(*pc.drive).failed == 1);
        CHECK(pc.read("saves/gba/One.srm") == "1");

        // Stopped half way, it says so: what's left isn't taken for synced.
        google.damaged = false;
        app::DriveResult halted;
        QObject context;
        QObject::connect(pc.drive.get(), &app::Drive::finished, &context, [&](const app::DriveResult& now) { halted = now; });
        waitFor(*pc.drive, &app::Drive::finished, [&] { pc.drive->sync({}); pc.drive->stop(); });
        CHECK(halted.stopped);
        CHECK(pc.read("saves/gba/One.srm") == "1");
        CHECK_FALSE(sync(*pc.drive).stopped);
        CHECK(pc.read("saves/gba/One.srm") == "one more");

        // The user took the permission back.
        google.revoked = true;
        pc.open(google);
        CHECK(sync(*pc.drive).signedOut);
        CHECK_FALSE(pc.drive->linked());
    }
}
