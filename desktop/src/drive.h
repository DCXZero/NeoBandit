// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "datafolder.h"

class QNetworkAccessManager;
class QTcpServer;
class QTcpSocket;
class QThread;

namespace app {

/** Where Google is, and who this app is to it: other places for the tests. */
struct DriveService {
    QString clientId, clientSecret;
    QString signIn = "https://accounts.google.com/o/oauth2/v2/auth";
    QString token = "https://oauth2.googleapis.com/token";
    QString user = "https://www.googleapis.com/oauth2/v3/userinfo";
    QString files = "https://www.googleapis.com/drive/v3/files";
    QString upload = "https://www.googleapis.com/upload/drive/v3/files";

    /** The one this copy was built with (see CMakeLists.txt); without its id there's no Drive in it. */
    static DriveService ours();
    bool available() const { return !clientId.isEmpty(); }
};

/** What to sync. */
struct DriveScope {
    /** The systems whose states go too: their folders, and those of the pictures (by core). */
    QStringList states, previews;
    /** Only the saves and states of this one (its folder), with the cores' own saves; empty: all. */
    QString onlySystem;
};

struct DriveResult {
    int uploaded = 0, downloaded = 0, failed = 0;
    /** Why it stopped, or empty. */
    QString problem;
    /** Google no longer accepts the account's permission. */
    bool signedOut = false;
    /** stop() was called: something may be left. */
    bool stopped = false;
};

/** Which copy of a file goes over the other. */
enum class DriveAction { Nothing, Upload, Download };

/** [last]: what both had after the last sync, or empty. Both changed, or never synced: the newer one, by its date. */
DriveAction driveAction(const QByteArray& last, const QByteArray& local, const QByteArray& remote, qint64 localTime, qint64 remoteTime);

/** A path of Drive's that can be a file of ours: it doesn't leave its folder. */
bool isSafeDrivePath(const QString& path);

/**
 * The saves in the user's Google Drive, in the app's own hidden folder there, with the same files as on Android:
 * each device has the others' saves. Only that folder is asked for: nothing else of the user's Drive can be seen.
 *
 * The account and what was synced last are in one file, which isn't in the folder that is shared or copied.
 */
class Drive : public QObject {
    Q_OBJECT

public:
    Drive(const DataFolder& data, QString file, DriveService service, QObject* parent = nullptr);
    ~Drive() override;

    bool available() const { return service.available(); }
    bool linked() const { return !refreshToken.isEmpty(); }
    /** Its address; empty if it isn't known. */
    QString account() const { return email; }
    QDateTime lastSync() const { return synced; }

    /** Opens Google's page in the browser. linkEnded() comes when the user answers there. */
    void link(const std::function<bool(const QUrl&)>& openBrowser);
    void cancelLink();
    bool linking() const { return server != nullptr; }
    /** Forgets the account here. Not at Google: the other devices would lose it too. */
    void unlink();

    /** On another thread; finished() comes at the end. Nothing if one is running. */
    void sync(const DriveScope& scope);
    bool syncing() const { return worker != nullptr; }
    /** Stops after the file it's at. */
    void stop() { stopped = true; }

signals:
    /** [problem]: empty when it worked. */
    void linkEnded(const QString& problem);
    /** The account, or the last sync's date. */
    void changed();
    void progress(int done, int all);
    void finished(const app::DriveResult& result);

private:
    struct Remote {
        QString id;
        QByteArray md5;
        qint64 time = 0, size = 0;
    };
    struct Local {
        QString path;
        qint64 time = 0, size = 0;
    };
    /** What both sides had after the last sync, and the local date then: with it, the file needn't be read. */
    struct Synced {
        QByteArray md5;
        qint64 time = 0;
    };
    struct Folder {
        /** Its name on Drive, and where it is here. */
        QString name, path;
        std::function<bool(const QString& path, qint64 size)> includes;
    };

    void load();
    void save() const;
    void readCallback(QTcpSocket* socket);
    void endLink(const QString& problem);

    // On the thread that syncs.
    DriveResult run(const DriveScope& scope);
    void syncFolder(QNetworkAccessManager& network, const Folder& folder, DriveResult& result);
    QString folderId(QNetworkAccessManager& network, const QString& name);
    QHash<QString, Remote> remoteFiles(QNetworkAccessManager& network, const QString& folder);
    static QHash<QString, Local> localFiles(const Folder& folder);
    void refresh(QNetworkAccessManager& network);
    /** The answer; throws if it isn't a good one. */
    QByteArray ask(QNetworkAccessManager& network, const QByteArray& verb, const QUrl& url, const QByteArray& body = {}, const QByteArray& type = {});

    const DataFolder& data;
    const QString file;
    const DriveService service;

    // Only the window's thread changes them, and not while a sync runs.
    QString refreshToken, email;
    QDateTime synced;
    // While one runs, the sync's.
    QHash<QString, Synced> last;
    /** On Drive, by their names. */
    QHash<QString, QString> folderIds;
    QString accessToken;
    QDateTime accessEnds;

    std::unique_ptr<QThread> worker;
    std::atomic<bool> stopped {false};

    QNetworkAccessManager* network;
    std::unique_ptr<QTcpServer> server;
    QByteArray verifier, state;
};

} // namespace app
