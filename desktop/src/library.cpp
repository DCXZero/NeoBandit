// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "library.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QJsonDocument>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>

#include <algorithm>
#include <atomic>
#include <map>
#include <optional>
#include <stdexcept>

#include "datafolder.h"
#include "bios/bios.h"
#include "library/filegroups.h"
#include "library/metadata.h"
#include "platform_sdl.h"
#include "scanner/serialscanner.h"
#include "util/files.h"
#include "util/zip.h"

namespace metadata = lemuroid::metadata;
namespace catalog = lemuroid::catalog;
namespace files = lemuroid::files;

namespace app {

namespace {

/** Track lists and playlists are a few KB; anything this big isn't one. */
constexpr qint64 MAX_LIST_SIZE = 4 * 1024 * 1024;

/** Hacks and translations have the original's file name too: the original first. */
constexpr const char* ORIGINAL_FIRST = " ORDER BY substr(romName, 1, length(name) + 1) = name || '.' DESC, id";

/** An open database, closed at the end. One per thread. */
class Database {
public:
    Database(const QString& file, bool readOnly) {
        // A name of its own: connections belong to the thread that opens them.
        static std::atomic<int> count { 0 };
        name = QString("library-%1").arg(count++);
        database = QSqlDatabase::addDatabase("QSQLITE", name);
        database.setDatabaseName(file);
        database.setConnectOptions(readOnly ? "QSQLITE_OPEN_READONLY" : "QSQLITE_BUSY_TIMEOUT=5000");
        if (!database.open()) logLine("Database " + file.toStdString() + ": " + database.lastError().text().toStdString());
    }
    ~Database() {
        database = {};
        QSqlDatabase::removeDatabase(name);
    }
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    QSqlQuery query(const QString& text, const QVariantList& values = {}) {
        QSqlQuery query(database);
        query.setForwardOnly(true);
        query.prepare(text);
        for (const auto& value : values) query.addBindValue(value);
        if (!query.exec()) logLine("Database: " + query.lastError().text().toStdString());
        return query;
    }
    bool begin() { return database.transaction(); }
    bool commit() { return database.commit(); }

private:
    QSqlDatabase database;
    QString name;
};

std::optional<std::string> textOf(const QSqlQuery& query, int column) {
    const auto value = query.value(column);
    return value.isNull() ? std::nullopt : std::optional(value.toString().toStdString());
}

QString toQt(const std::optional<std::string>& text) { return text ? QString::fromStdString(*text) : QString(); }

/** The game database that comes with the app. */
class GameDatabase {
public:
    explicit GameDatabase(const QString& file) : database(file, true) {}

    std::optional<metadata::GameMetadata> identify(const metadata::File& file) {
        metadata::Candidates candidates;
        if (metadata::needsCrcLookup(file)) candidates.byCrc = one("crc32 = ?", *file.crc);
        if (file.serial) candidates.bySerial = one("serial = ?", *file.serial);
        candidates.byFileName = one("romName = ?" + QString(ORIGINAL_FIRST), file.name);
        if (metadata::needsArcadeLookup(file)) {
            for (const auto& system : metadata::arcadeSystems()) {
                if (auto rom = one("system = '" + QString::fromStdString(system) + "' AND romName = ?", file.name)) {
                    candidates.arcade.push_back(*rom);
                }
            }
        }
        return metadata::identify(file, candidates);
    }

private:
    std::optional<metadata::Rom> one(const QString& condition, const std::string& value) {
        auto query = database.query("SELECT name, system, romName, developer, title, score FROM games WHERE " + condition + " LIMIT 1",
                                    {QString::fromStdString(value)});
        if (!query.next()) return std::nullopt;
        metadata::Rom rom;
        rom.name = textOf(query, 0);
        rom.system = textOf(query, 1);
        rom.romName = textOf(query, 2);
        rom.developer = textOf(query, 3);
        rom.title = textOf(query, 4);
        if (!query.value(5).isNull()) rom.score = query.value(5).toInt();
        return rom;
    }

    Database database;
};

void createTables(Database& database) {
    database.query("CREATE TABLE IF NOT EXISTS games (path TEXT PRIMARY KEY, system TEXT NOT NULL, title TEXT NOT NULL, "
                   "developer TEXT, coverName TEXT, score INTEGER, size INTEGER NOT NULL, modified INTEGER NOT NULL)");
    // Files that aren't games, for a scan not to read them all again. [rules]: what decided it.
    database.query("CREATE TABLE IF NOT EXISTS notGames (path TEXT PRIMARY KEY, size INTEGER NOT NULL, modified INTEGER NOT NULL, "
                   "rules TEXT NOT NULL)");
}

/**
 * With another game database than last time, marks every game as changed, to be read again: it may know them better.
 * Those in a drive that isn't plugged in are once it is, and a scan that's stopped goes on next time.
 */
void checkAgainWithNew(Database& library, const QString& gameDatabase) {
    const auto crc = files::crc32Of(gameDatabase.toStdString());
    if (!crc) return;
    const auto version = int32_t(*crc);
    auto last = library.query("PRAGMA user_version");
    if (last.next() && last.value(0).toInt() == version) return;
    last.finish();
    library.begin();
    library.query("UPDATE games SET modified = -1");
    library.query("PRAGMA user_version = " + QString::number(version));
    library.commit();
}

QString playedKey(const Game& game) { return QString::fromStdString(game.system->id) + '/' + game.fileName; }

/** What a scan reads of a file to know the game in it. */
metadata::File describe(const QString& path, const QString& relativePath, qint64 size) {
    const auto name = QFileInfo(path).fileName();
    metadata::File file;
    file.name = name.toStdString();
    file.size = size;
    file.path = relativePath.toStdString();
    const auto fullPath = path.toStdString();

    auto useHeader = [&](const lemuroid::scanner::DiskInfo& info) {
        file.serial = info.serial;
        file.systemDbName = info.systemId;
    };

    if (name.endsWith(".zip", Qt::CaseInsensitive)) {
        const auto entries = lemuroid::zip::list(fullPath);
        if (!entries) return file;
        const auto count = std::min(entries->size(), size_t(lemuroid::scanner::maxCheckedZipEntries()));
        for (size_t i = 0; i < count; i++) {
            const auto& entry = (*entries)[i];
            if (entry.isFolder() || !lemuroid::scanner::isGameEntry(int64_t(entry.compressedSize), size)) continue;
            // Described by the game in it. Games in folders inside the zip go by their name alone.
            file.name = entry.name.substr(entry.name.find_last_of("/\\") + 1);
            file.size = int64_t(entry.size);
            file.crc = files::crcToHex(entry.crc);
            const auto head = lemuroid::zip::start(fullPath, entry, lemuroid::scanner::bytesNeeded(file.name));
            useHeader(lemuroid::scanner::extractInfo(file.name, head.data(), head.size()));
            return file;
        }
    } else if (const auto needed = lemuroid::scanner::bytesNeeded(file.name); needed > 0) {
        QFile disk(path);
        if (disk.open(QIODevice::ReadOnly)) {
            const auto head = disk.read(qint64(needed));
            useHeader(lemuroid::scanner::extractInfo(file.name, reinterpret_cast<const uint8_t*>(head.constData()), size_t(head.size())));
        }
    }
    if (lemuroid::scanner::needsCrc(size, file.serial.has_value())) {
        if (const auto crc = files::crc32Of(fullPath)) file.crc = files::crcToHex(*crc);
    }
    return file;
}

/** Which of a folder's files belong to the same game. */
std::vector<lemuroid::filegroups::Group> grouped(const std::vector<QFileInfo>& infos) {
    std::vector<lemuroid::filegroups::File> group;
    group.reserve(infos.size());
    for (const auto& info : infos) {
        lemuroid::filegroups::File entry { info.fileName().toStdString(), std::nullopt };
        if (lemuroid::filegroups::isListFile(entry.name) && info.size() <= MAX_LIST_SIZE) {
            QFile text(info.absoluteFilePath());
            if (text.open(QIODevice::ReadOnly)) entry.contents = text.readAll().toStdString();
        }
        group.push_back(std::move(entry));
    }
    return lemuroid::filegroups::merge(group);
}

bool isIn(const QString& path, const QString& folder) {
    // A whole drive ("D:/") already ends in one.
    return path.startsWith(folder.endsWith('/') ? folder : folder + '/');
}

/** A copy of a BIOS file. One known by its contents may be inside a zip; the arcade ones stay zipped. */
bool copyBiosFile(const QString& path, const lemuroid::bios::Match& match, const QString& to) {
    if (!match.byCrc || !path.endsWith(".zip", Qt::CaseInsensitive)) return QFile::copy(path, to);
    const auto crc = lemuroid::bios::supportedBios()[match.index].externalCRC32;
    const auto entries = lemuroid::zip::list(path.toStdString());
    if (!crc || !entries) return false;
    const auto entry = std::ranges::find(*entries, files::lowercase(*crc), [](const auto& one) { return files::crcToHex(one.crc); });
    return entry != entries->end() && lemuroid::zip::extract(path.toStdString(), *entry, to.toStdString());
}

} // namespace

Library::Library(QString file, QString playedFile, QString database, QString biosFolder)
        : file(std::move(file)), playedFile(std::move(playedFile)), database(std::move(database)), biosFolder(std::move(biosFolder)) {
    {
        Database library(this->file, false);
        createTables(library);
    }
    loadPlayed();
    load();
}

Library::~Library() {
    cancelled = true;
    if (worker) worker->wait();
}

void Library::loadPlayed() {
    const auto text = readFile(playedFile.toStdString());
    if (!text) return;
    const auto json = QJsonDocument::fromJson(QByteArray(reinterpret_cast<const char*>(text->data()), qsizetype(text->size())));
    if (json.isObject()) {
        played = json.object();
        return;
    }
    // Not lost when the new one is written.
    logLine("Favorites, play time and names can't be read: kept in playtime.json.damaged");
    writeFile(playedFile.toStdString() + ".damaged", text->data(), text->size());
}

void Library::load() {
    list.clear();
    // Declared before its queries: they end first.
    Database library(file, false);
    auto rows = library.query("SELECT g.path, g.system, g.title, g.developer, g.coverName, g.size, g.modified, g.score FROM games g");
    while (rows.next()) {
        Game game;
        game.path = rows.value(0).toString();
        game.system = catalog::findSystemById(rows.value(1).toString().toStdString());
        if (game.system == nullptr) continue;
        game.fileName = game.path.mid(game.path.lastIndexOf('/') + 1);
        game.title = game.usualTitle = rows.value(2).toString();
        game.developer = rows.value(3).toString();
        game.coverName = rows.value(4).toString();
        game.size = rows.value(5).toLongLong();
        game.modified = rows.value(6).toLongLong();
        if (!rows.value(7).isNull()) game.score = rows.value(7).toInt();
        list.push_back(std::move(game));
    }
    for (auto& game : list) {
        const auto stats = played.value(playedKey(game)).toObject();
        game.favorite = stats.value("favorite").toBool();
        game.lastPlayed = QDateTime::fromString(stats.value("lastPlayed").toString(), Qt::ISODate);
        game.secondsPlayed = stats.value("seconds").toInteger();
        if (const auto name = stats.value("name").toString(); !name.isEmpty()) game.title = name;
    }
    sort();
}

void Library::sort() {
    std::sort(list.begin(), list.end(), [](const Game& a, const Game& b) {
        const int order = QString::compare(a.title, b.title, Qt::CaseInsensitive);
        return order != 0 ? order < 0 : a.path < b.path;
    });
}

const Game* Library::find(const QString& path) const {
    const auto found = std::find_if(list.begin(), list.end(), [&](const Game& game) { return game.path == path; });
    return found == list.end() ? nullptr : &*found;
}

const Game* Library::lastPlayed() const {
    const Game* last = nullptr;
    for (const auto& game : list) if (game.lastPlayed.isValid() && (last == nullptr || game.lastPlayed > last->lastPlayed)) last = &game;
    return last;
}

QHash<QString, QString> Library::systemsOf(const QSet<QString>& names) const {
    QHash<QString, QString> systems;
    if (names.isEmpty()) return systems;
    Database games(database, true);
    auto rows = games.query("SELECT romName, system FROM games");
    while (rows.next()) {
        const auto name = rows.value(0).toString();
        const auto stem = name.left(name.lastIndexOf('.'));
        if (names.contains(stem) && !systems.contains(stem)) systems.insert(stem, rows.value(1).toString());
    }
    return systems;
}

void Library::savePlayed(const Game& game) {
    QJsonObject stats;
    if (game.favorite) stats["favorite"] = true;
    if (game.lastPlayed.isValid()) stats["lastPlayed"] = game.lastPlayed.toUTC().toString(Qt::ISODate);
    if (game.secondsPlayed > 0) stats["seconds"] = game.secondsPlayed;
    if (game.hasOwnName()) stats["name"] = game.title;
    if (stats.isEmpty()) played.remove(playedKey(game));
    else played[playedKey(game)] = stats;
    const auto text = QJsonDocument(played).toJson();
    if (!writeFile(playedFile.toStdString(), text.constData(), size_t(text.size()))) logLine("Favorites, play time and names couldn't be saved");
}

void Library::setFavorite(const QString& path, bool favorite) {
    if (auto* game = const_cast<Game*>(find(path))) {
        game->favorite = favorite;
        savePlayed(*game);
        emit favoriteChanged(int(game - list.data()));
    }
}

void Library::setName(const QString& path, const QString& name) {
    if (auto* game = const_cast<Game*>(find(path))) {
        const auto chosen = name.simplified();
        game->title = chosen.isEmpty() ? game->usualTitle : chosen;
        savePlayed(*game);
        sort();
        emit changed();
    }
}

void Library::setPlayed(const QString& path) {
    if (auto* game = const_cast<Game*>(find(path))) {
        game->lastPlayed = QDateTime::currentDateTime();
        savePlayed(*game);
        emit changed();
    }
}

QStringList Library::filesOf(const QString& path) const {
    QStringList files {path};
    const QFileInfo main(path);
    if (!lemuroid::filegroups::isListFile(main.fileName().toStdString())) return files;
    const auto all = main.dir().entryInfoList(QDir::Files);
    const std::vector<QFileInfo> infos(all.begin(), all.end());
    const auto groups = grouped(infos);
    const auto game = std::ranges::find(groups, main.fileName(), [&](const auto& group) { return infos[group.primary].fileName(); });
    if (game == groups.end()) return files;
    for (const auto index : game->data) {
        // Two track lists may share a track: the other game still needs it.
        const bool shared = std::ranges::any_of(groups, [&](const auto& group) { return group.primary != game->primary && std::ranges::count(group.data, index) > 0; });
        if (!shared) files << infos[index].absoluteFilePath();
    }
    return files;
}

void Library::forget(const QString& path) {
    Database(file, false).query("DELETE FROM games WHERE path = ?", {path});
    std::erase_if(list, [&](const Game& game) { return game.path == path; });
    emit changed();
}

void Library::addPlayTime(const QString& path, qint64 seconds) {
    if (seconds <= 0) return;
    if (auto* game = const_cast<Game*>(find(path))) {
        game->secondsPlayed += seconds;
        savePlayed(*game);
        emit changed();
    }
}

void Library::scan(const QStringList& folders) {
    if (worker) {
        // Started over with the new folders once the running one stops.
        nextFolders = folders;
        scanAgain = true;
        cancelled = true;
        return;
    }
    cancelled = false;
    worker.reset(QThread::create([this, folders] { runScan(folders); }));
    worker->setObjectName("Library scan");
    worker->start(QThread::LowPriority);
    // None yet, but it's looking.
    emit scanProgress(0, 0, 0);
}

/** On its own thread. */
void Library::runScan(const QStringList& folders) {
    QString problem;
    try {
        problem = lookForGames(folders);
    } catch (const std::exception& error) {
        logLine(std::string("The games couldn't be looked for: ") + error.what());
    }
    QMetaObject::invokeMethod(this, [this, problem] {
        worker->wait();
        worker.reset();
        load();
        emit changed();
        if (scanAgain) {
            scanAgain = false;
            scan(nextFolders);
        } else {
            emit scanFinished(problem);
        }
    }, Qt::QueuedConnection);
}

/** Puts a BIOS file where the cores look for it, unless it's there. */
void Library::copyBios(const QString& path, const lemuroid::bios::Match& match) const {
    const auto target = lemuroid::bios::planImport(biosFolder.toStdString(), match, QDateTime::currentMSecsSinceEpoch());
    if (!target) return;
    const auto to = QString::fromStdString(*target);
    QDir().mkpath(QFileInfo(to).absolutePath());
    QFile::remove(to + ".tmp");
    if (!copyBiosFile(path, match, to + ".tmp")) return;
    QFile::remove(to);
    QFile::rename(to + ".tmp", to);
    logLine("BIOS copied: " + QFileInfo(path).fileName().toStdString());
}

/** Some cores look in a folder of their own, such as dc: the files put anywhere in the BIOS folder go there. */
void Library::sortBios() const {
    const auto tidied = lemuroid::bios::tidy(biosFolder.toStdString());
    for (const auto& name : tidied.moved) logLine("BIOS put in its place: " + name);
    for (const auto& name : tidied.removed) logLine("BIOS that was there twice, one removed: " + name);
}

/** Returns a folder that couldn't be read, or nothing. */
QString Library::lookForGames(const QStringList& folders) {
    QElapsedTimer time;
    time.start();
    QString problem;
    sortBios();
    int found = 0, read = 0;
    {
        Database library(file, false);
        GameDatabase database(this->database);

        struct Known {
            qint64 size, modified;
        };
        checkAgainWithNew(library, this->database);
        QHash<QString, Known> known;
        auto rows = library.query("SELECT path, size, modified FROM games");
        while (rows.next()) known.insert(rows.value(0).toString(), {rows.value(1).toLongLong(), rows.value(2).toLongLong()});
        rows.finish();
        QHash<QString, Known> notGames;
        // The app and its database say what's a game; the folder names below the user's, sometimes of which system.
        const auto changed = [](const QString& path) { return QString::number(QFileInfo(path).lastModified().toMSecsSinceEpoch()); };
        const auto rules = QStringList({changed(QCoreApplication::applicationFilePath()), changed(this->database), folders.join('|')}).join(' ');
        auto others = library.query("SELECT path, size, modified FROM notGames WHERE rules = ?", {rules});
        while (others.next()) notGames.insert(others.value(0).toString(), {others.value(1).toLongLong(), others.value(2).toLongLong()});
        others.finish();
        std::vector<QVariantList> newNotGames;

        QSet<QString> extensions;
        for (const auto& extension : catalog::supportedExtensions()) extensions.insert(QString::fromStdString(extension));
        extensions.insert("zip");

        QSet<QString> seen;
        // Written at the end, all at once: a game that starts meanwhile can note its time.
        std::vector<QVariantList> games;
        // All of them first: how much there is to do is known then.
        struct Files {
            QString above;
            std::map<QString, std::vector<QFileInfo>> byFolder;
        };
        std::vector<Files> toRead;
        int done = 0, all = 0;
        for (const auto& folder : folders) {
            const QFileInfo root(folder);
            if (!root.isDir() || !root.isReadable()) {
                problem = folder;
                continue;
            }
            // Folder names inside the user's folder, and its own, tell the system; those above it don't.
            auto& byFolder = toRead.emplace_back(Files {root.absolutePath(), {}}).byFolder;
            QDirIterator walk(root.absoluteFilePath(), QDir::Files | QDir::NoDotAndDotDot,
                              QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
            while (walk.hasNext() && !cancelled) {
                const auto info = walk.nextFileInfo();
                const auto name = info.fileName();
                if (extensions.contains(info.suffix().toLower()) ||
                    lemuroid::bios::isKnownBiosName(name.toStdString(), info.size())) {
                    byFolder[info.absolutePath()].push_back(info);
                    all++;
                }
            }
        }
        for (const auto& [above, byFolder] : toRead) {
            for (const auto& [path, infos] : byFolder) {
                if (cancelled) break;
                for (const auto& game : grouped(infos)) {
                    if (cancelled) break;
                    emit scanProgress(found, done, all);
                    done += 1 + int(game.data.size());
                    const auto& info = infos[game.primary];
                    const auto gamePath = info.absoluteFilePath();
                    // A folder inside another of the list.
                    if (seen.contains(gamePath)) continue;
                    const qint64 size = info.size(), modified = info.lastModified().toMSecsSinceEpoch();
                    if (const auto old = known.constFind(gamePath); old != known.constEnd() && old->size == size && old->modified == modified) {
                        seen.insert(gamePath);
                        found++;
                        continue;
                    }
                    if (const auto old = notGames.constFind(gamePath); old != notGames.constEnd() && old->size == size && old->modified == modified) continue;
                    auto relative = gamePath.mid(above.size());
                    while (relative.startsWith('/')) relative.remove(0, 1);
                    const auto described = describe(gamePath, relative, size);
                    read++;
                    // BIOS files lying among the games go where the cores look for them.
                    const auto fileName = info.fileName().toStdString();
                    if (const auto match = game.data.empty() ? lemuroid::bios::find(fileName, size, described.crc) : std::nullopt) {
                        copyBios(gamePath, *match);
                        continue;
                    }
                    const auto identified = database.identify(described);
                    const auto* system = identified && identified->system ? catalog::findSystemByDbName(*identified->system) : nullptr;
                    const auto visible = catalog::visibleSystems();
                    if (system == nullptr || std::find(visible.begin(), visible.end(), system) == visible.end()) {
                        newNotGames.push_back({gamePath, size, modified, rules});
                        continue;
                    }

                    auto title = toQt(identified->name);
                    if (title.isEmpty()) title = info.completeBaseName();
                    // "https://.../Named_Boxarts/<name>.png"
                    const auto address = toQt(identified->thumbnail);
                    const auto cover = address.section("/Named_Boxarts/", 1).section(".png", 0, -2);
                    games.push_back({gamePath, QString::fromStdString(system->id), title, toQt(identified->developer), cover,
                                     identified->score ? QVariant(*identified->score) : QVariant(), size, modified});
                    seen.insert(gamePath);
                    found++;
                }
            }
        }
        library.begin();
        if (notGames.isEmpty()) library.query("DELETE FROM notGames");
        for (const auto& one : newNotGames) library.query("INSERT OR REPLACE INTO notGames (path, size, modified, rules) VALUES (?, ?, ?, ?)", one);
        for (const auto& game : games) {
            library.query("INSERT OR REPLACE INTO games (path, system, title, developer, coverName, score, size, modified) VALUES (?, ?, ?, ?, ?, ?, ?, ?)", game);
        }
        // Games that are gone. Those of a folder that can't be read now (a drive that isn't plugged in)
        // stay; those of a folder the user took out of the list don't.
        if (!cancelled) {
            for (auto old = known.constBegin(); old != known.constEnd(); ++old) {
                if (seen.contains(old.key())) continue;
                const bool unreadable = std::any_of(folders.begin(), folders.end(), [&](const QString& folder) {
                    const QFileInfo info(folder);
                    return isIn(old.key(), folder) && !(info.isDir() && info.isReadable());
                });
                if (!unreadable) library.query("DELETE FROM games WHERE path = ?", {old.key()});
            }
        }
        library.commit();
    }
    logLine("Library: " + std::to_string(found) + " games, " + std::to_string(read) + " files read, " + std::to_string(time.elapsed()) + " ms");
    return problem;
}

} // namespace app
