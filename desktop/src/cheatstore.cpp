// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "cheatstore.h"

#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QThread>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <memory>

#include "platform_sdl.h"
#include "translate.h"
#include "util/files.h"

namespace cheats = lemuroid::cheats;
namespace files = lemuroid::files;

namespace app {

namespace {

const QString DATABASE = "https://raw.githubusercontent.com/libretro/libretro-database/master/cht/";
const QString FBNEO_DATABASE = "https://raw.githubusercontent.com/finalburnneo/FBNeo-cheats/master/cheats/";

QNetworkRequest request(const QString& address, int timeout) {
    QNetworkRequest query(QUrl::fromEncoded(address.toLatin1()));
    query.setTransferTimeout(timeout);
    return query;
}

QString encoded(const QString& name) { return QString::fromLatin1(QUrl::toPercentEncoding(name)); }

const cheats::Index& index() {
    static const cheats::Index names = [] {
        QFile file(":/data/cheats-index.txt");
        return cheats::Index(file.open(QIODevice::ReadOnly) ? file.readAll().toStdString() : std::string());
    }();
    return names;
}

std::string text(const std::vector<uint8_t>& bytes) { return {bytes.begin(), bytes.end()}; }

} // namespace

CheatStore::CheatStore(const DataFolder& data, const lemuroid::catalog::GameSystem& system, const QString& title,
                       const QStringList& otherNames, QObject* parent, QNetworkAccessManager* sharedNetwork)
        : QObject(parent), data(data), system(system), title(title), network(sharedNetwork != nullptr ? sharedNetwork : new QNetworkAccessManager(this)) {
    for (const auto& name : QStringList(title) + otherNames) {
        if (name.isEmpty() || !sources.isEmpty()) continue;
        for (const auto& source : index().match(system.libretroFullName, name.toStdString())) sources << QString::fromStdString(source);
    }
}

QString CheatStore::fileName() const { return QString::fromStdString(cheats::chtFileName(title.toStdString())); }

bool CheatStore::hasFile() const { return files::exists(files::join(data.cheats(system.folder), fileName().toStdString())); }

void CheatStore::load() {
    if (known) return emit loaded();
    const auto path = files::join(data.cheats(system.folder), fileName().toStdString());
    if (files::exists(path)) {
        const auto bytes = readFile(path);
        if (!bytes) return emit failed(tl("This game's cheats file can't be read:") + '\n' + QDir::toNativeSeparators(QString::fromStdString(path)));
        list = cheats::parseCht(text(*bytes));
        known = true;
        return emit loaded();
    }
    if (sources.isEmpty()) {
        known = true;
        return emit loaded();
    }
    download([this](CheatList found) {
        known = true;
        change(std::move(found));
        emit loaded();
    });
}

bool CheatStore::change(CheatList changed) {
    list = std::move(changed);
    const auto content = cheats::writeCht(list);
    return writeFile(files::join(data.cheats(system.folder), fileName().toStdString()), content.data(), content.size());
}

void CheatStore::restore() {
    download([this](const CheatList& found) {
        int count = 0;
        const bool saved = change(cheats::restoreDatabase(list, found, count));
        emit restored(count);
        if (!saved) emit failed(tl("The cheats couldn't be saved. They'll be here until the game is closed."));
    });
}

void CheatStore::download(std::function<void(CheatList)> done) {
    if (downloading) return;
    downloading = true;
    next(0, {}, std::move(done));
}

void CheatStore::next(int number, std::vector<CheatList> found, std::function<void(CheatList)> done) {
    if (number == sources.size()) {
        downloading = false;
        if (found.empty()) return emit failed(tl("The cheats aren't in the database any more."));
        return done(cheats::mergeDownloaded(found));
    }
    auto* reply = network->get(request(DATABASE + encoded(QString::fromStdString(system.libretroFullName)) + '/' +
                                       encoded(sources[number] + ".cht"), 20000));
    connect(reply, &QNetworkReply::finished, this, [this, reply, number, found = std::move(found), done = std::move(done)]() mutable {
        reply->deleteLater();
        const auto content = reply->readAll().toStdString();
        // One that isn't there any more doesn't matter; one that fails does: the list would stay incomplete for good.
        if (reply->error() != QNetworkReply::ContentNotFoundError) {
            // A page to sign in to the Wi-Fi isn't a cheats file.
            if (reply->error() != QNetworkReply::NoError || !cheats::looksLikeCht(content)) {
                logLine("Cheats not downloaded: " + reply->errorString().toStdString());
                downloading = false;
                return emit failed(tl("The cheats for this game couldn't be downloaded. Check your connection and try again."));
            }
            found.push_back(cheats::parseCht(content));
        }
        next(number + 1, std::move(found), std::move(done));
    });
}

// FBNeo's

namespace {

constexpr int WAIT_FOR_ALL = 10000, WAIT_FOR_ONE = 6000;
constexpr qint64 DAY = 24 * 60 * 60;

enum class Answer { Found, None, Failed };

/** The set [romset] is a version of, or empty. */
std::string parentOf(const std::string& romset) {
    QFile file(":/data/fbneo-romsets.tsv");
    if (!file.open(QIODevice::ReadOnly)) return {};
    const auto start = QByteArray::fromStdString(romset) + '\t';
    while (!file.atEnd()) {
        const auto line = file.readLine();
        if (line.startsWith(start)) return line.split('\t').value(1).trimmed().toStdString();
    }
    return {};
}

class FbneoDownload {
public:
    explicit FbneoDownload(std::string folder) : folder(std::move(folder)) { clock.start(); }

    bool has(const std::string& name) const { return files::exists(files::join(folder, name + ".ini")); }

    /** With the files it includes, kept first: the game's is only there once complete. */
    Answer get(const std::string& name, int depth = 0) {
        QByteArray bytes;
        if (const auto answer = fetch(name, bytes); answer != Answer::Found) return answer;
        for (const auto& included : cheats::fbneo::includes(bytes.toStdString())) {
            if (!cheats::fbneo::isValidName(included) || has(included) || depth == 2) continue;
            if (get(included, depth + 1) != Answer::Found) return Answer::Failed;
        }
        return writeFile(files::join(folder, name + ".ini"), bytes.constData(), size_t(bytes.size())) ? Answer::Found : Answer::Failed;
    }

private:
    Answer fetch(const std::string& name, QByteArray& bytes) {
        const int left = int(std::min<qint64>(WAIT_FOR_ONE, WAIT_FOR_ALL - clock.elapsed()));
        if (left <= 0) return Answer::Failed;
        QEventLoop loop;
        std::unique_ptr<QNetworkReply> reply(network.get(request(FBNEO_DATABASE + encoded(QString::fromStdString(name)) + ".ini", left)));
        QObject::connect(reply.get(), &QNetworkReply::finished, &loop, &QEventLoop::quit);
        // The transfer's own limit starts again with every byte.
        QTimer::singleShot(left, &loop, &QEventLoop::quit);
        // The app is closing.
        QTimer interrupted;
        QObject::connect(&interrupted, &QTimer::timeout, &loop, [&loop] { if (QThread::currentThread()->isInterruptionRequested()) loop.quit(); });
        interrupted.start(100);
        if (!reply->isFinished()) loop.exec();
        if (!reply->isFinished()) return Answer::Failed;
        if (reply->error() == QNetworkReply::ContentNotFoundError) return Answer::None;
        bytes = reply->readAll();
        return reply->error() == QNetworkReply::NoError && cheats::fbneo::looksLikeCheatFile(bytes.toStdString()) ? Answer::Found : Answer::Failed;
    }

    const std::string folder;
    QElapsedTimer clock;
    QNetworkAccessManager network;
};

} // namespace

bool getFbneoCheats(const std::string& fileName, const DataFolder& data) {
    const auto romset = cheats::fbneo::romset(fileName);
    if (romset.empty()) return true;
    const auto folder = files::join(files::join(data.bios(), "fbneo"), "cheats");
    if (!QDir().mkpath(QString::fromStdString(folder))) return true;
    FbneoDownload download(folder);
    if (download.has(romset)) return true;
    // Games with none aren't asked for each time: once a month, or in an hour if there was no connection.
    const auto noteFile = files::join(folder, romset + ".none");
    if (const auto note = readFile(noteFile)) {
        const auto until = QByteArray(reinterpret_cast<const char*>(note->data()), qsizetype(note->size())).toLongLong();
        const auto now = QDateTime::currentSecsSinceEpoch();
        if (until > now && until - now <= 30 * DAY) return true;
    }
    auto answer = download.get(romset);
    // The core uses the parent's for a version with none.
    if (const auto parent = parentOf(romset); answer == Answer::None && cheats::fbneo::isValidName(parent) && !download.has(parent)) {
        answer = download.get(parent);
        if (answer == Answer::Found) logLine("FBNeo's cheats downloaded: " + parent);
        if (answer == Answer::Found) answer = Answer::None;
    } else if (answer == Answer::Found) {
        logLine("FBNeo's cheats downloaded: " + romset);
    }
    if (answer == Answer::Found) {
        files::remove(noteFile);
        return true;
    }
    if (answer == Answer::Failed) logLine("FBNeo's cheats couldn't be downloaded");
    const auto until = std::to_string(QDateTime::currentSecsSinceEpoch() + (answer == Answer::None ? 30 * DAY : 60 * 60));
    writeFile(noteFile, until.data(), until.size());
    return answer == Answer::None;
}

// Every game's

namespace {

constexpr int DOWNLOADS_AT_ONCE = 6;
/** In a row, before giving up. */
constexpr int MOST_FAILURES = 3;

} // namespace

CheatDownloads::CheatDownloads(const DataFolder& data, QObject* parent) : QObject(parent), data(data), network(new QNetworkAccessManager(this)) {}

CheatDownloads::~CheatDownloads() {
    if (!worker) return;
    worker->requestInterruption();
    worker->wait();
}

void CheatDownloads::start(const std::vector<Game>& games) {
    if (done < all) return;
    // After too many failures it may still be reading the list.
    if (worker) worker->wait();
    waiting.clear();
    arcade.clear();
    done = failures = 0;
    round++;
    for (const auto& game : games) {
        const auto& core = game.system->cores.front().coreId;
        if (core == "FBNEO") arcade.push_back(game.fileName.toStdString());
        else if (cheats::coreAppliesCheats(core)) waiting.push_back(game);
    }
    // From the back.
    std::ranges::reverse(waiting);
    all = int(waiting.size() + arcade.size());
    emit progress(0, all);
    if (all == 0) return emit finished(false);
    for (int i = 0; i < DOWNLOADS_AT_ONCE; i++) next();
    if (arcade.empty()) return;
    worker.reset(QThread::create([this, round = round] {
        for (const auto& name : arcade) {
            if (QThread::currentThread()->isInterruptionRequested()) return;
            const bool got = getFbneoCheats(name, data);
            QMetaObject::invokeMethod(this, [this, got, round] { ended(!got, round); }, Qt::QueuedConnection);
        }
    }));
    worker->start();
}

void CheatDownloads::next() {
    // Looking for each game's in the index takes a moment: the window goes on meanwhile.
    QTimer::singleShot(0, this, [this] {
        if (waiting.empty()) return;
        const auto game = std::move(waiting.back());
        waiting.pop_back();
        auto* store = new CheatStore(data, *game.system, game.usualTitle, {game.coverName}, this, network);
        const auto end = [this, store, round = round](bool failed) {
            store->deleteLater();
            ended(failed, round);
            next();
        };
        if (store->hasFile() || !store->inDatabase()) return end(false);
        connect(store, &CheatStore::loaded, this, [end] { end(false); });
        connect(store, &CheatStore::failed, this, [end] { end(true); });
        store->load();
    });
}

void CheatDownloads::ended(bool failed, int ofRound) {
    if (done >= all || ofRound != round) return;
    failures = failed ? failures + 1 : 0;
    done++;
    if (failures >= MOST_FAILURES) {
        waiting.clear();
        if (worker) worker->requestInterruption();
        done = all;
    }
    emit progress(done, all);
    if (done == all) emit finished(failures >= MOST_FAILURES);
}

} // namespace app
