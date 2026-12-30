// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QByteArray>
#include <QCoreApplication>
#include <QDateTime>
#include <QHash>
#include <QSettings>
#include <QStandardPaths>
#include <QStringList>

#include <algorithm>
#include <map>
#include <optional>
#include <vector>

#include "bindings.h"
#include "coreoptions/coreoptions.h"
#include "microphone.h"
#include "player.h"
#include "texts.h"
#include "theme.h"
#include "touch/touchsettings.h"

namespace app {

/** Before a keyboard's id, for Settings::playerOf(). */
inline const QString KEYBOARD_PLAYER = "keyboard-";

/** The user's choices, in settings.ini. Only for the window's thread. */
class Settings {
public:
    explicit Settings(const QString& file) : store(file, QSettings::IniFormat) {}

    QStringList gameFolders() const { return store.value("library/folders").toStringList(); }
    void setGameFolders(const QStringList& folders) { store.setValue("library/folders", folders); }
    bool downloadCovers() const { return store.value("library/covers", true).toBool(); }
    void setDownloadCovers(bool on) { store.setValue("library/covers", on); }
    int coverSize() const { return qBound(100, store.value("library/coverSize", 160).toInt(), 280); }
    void setCoverSize(int size) { store.setValue("library/coverSize", size); }
    /** One game per row, instead of a grid of covers. Each of the library's pages has its own; the systems share one. */
    bool listView(const QString& page) const { return store.value("library/listView-" + page, false).toBool(); }
    void setListView(const QString& page, bool on) { store.setValue("library/listView-" + page, on); }
    /** The chosen game's art and details, next to the list. */
    bool details() const { return store.value("library/details", true).toBool(); }
    void setDetails(bool on) { store.setValue("library/details", on); }
    int listCoverSize() const { return qBound(50, store.value("library/listCoverSize", 90).toInt(), 230); }
    void setListCoverSize(int size) { store.setValue("library/listCoverSize", size); }

    /** One of artworks(). */
    QString artwork() const { return store.value("library/artwork", "boxart").toString(); }
    void setArtwork(const QString& id) { store.setValue("library/artwork", id); }
    /** Those of arcade games are often flyers: a picture of the game says more. As on Android (CoverUrls.kt). */
    static QString defaultSystemArtwork(const QString& system) { return system == "fbneo" || system == "mame2003plus" ? "snap" : QString(); }
    /** Of a system (its database name); empty: the general one. */
    QString systemArtwork(const QString& system) const {
        const auto id = store.value("library/artworks/" + system, defaultSystemArtwork(system)).toString();
        return id == GENERAL ? QString() : id;
    }
    void setSystemArtwork(const QString& system, const QString& id) {
        const auto key = "library/artworks/" + system;
        if (id == defaultSystemArtwork(system)) store.remove(key);
        else store.setValue(key, id.isEmpty() ? QString(GENERAL) : id);
    }
    /** Those that have one. */
    QHash<QString, QString> systemArtworks() const {
        QHash<QString, QString> own;
        for (const auto& system : lemuroid::catalog::allSystems()) {
            const auto name = QString::fromStdString(system.dbName), id = systemArtwork(name);
            if (!id.isEmpty()) own[name] = id;
        }
        return own;
    }
    void clearSystemArtworks() { store.remove("library/artworks"); }
    /** One of languages(); empty: the system's. The app takes it when it starts. */
    QString language() const { return store.value("app/language").toString(); }
    void setLanguage(const QString& language) { store.setValue("app/language", language); }
    /** "system", "light", "dark" or "black". */
    QString theme() const { return store.value("app/theme", "system").toString(); }
    void setTheme(const QString& theme) { store.setValue("app/theme", theme); }
    /** "system" or one of accentColors(). */
    QString accentColor() const { return store.value("app/color", "system").toString(); }
    void setAccentColor(const QString& color) { store.setValue("app/color", color); }
    bool backgroundTint() const { return store.value("app/backgroundTint", true).toBool(); }
    void setBackgroundTint(bool on) { store.setValue("app/backgroundTint", on); }
    Look look() const { return {theme(), accentColor(), backgroundTint()}; }
    /** The part of the library shown first: a GameFilter::Kind other than Group. */
    int startScreen() const { return qBound(0, store.value("app/startScreen", 0).toInt(), 4); }
    void setStartScreen(int kind) { store.setValue("app/startScreen", kind); }
    /** The first-launch setup is over. */
    bool setupDone() const { return store.value("app/setupDone", false).toBool(); }
    void setSetupDone(bool done) { store.setValue("app/setupDone", done); }
    bool toolbar() const { return store.value("app/toolbar", true).toBool(); }
    void setToolbar(bool on) { store.setValue("app/toolbar", on); }
    bool openLastGame() const { return store.value("app/openLastGame", false).toBool(); }
    void setOpenLastGame(bool on) { store.setValue("app/openLastGame", on); }
    /** The full-screen UI, for gamepads: 0, never; 1, if there's a gamepad; 2, always. */
    int startBigScreen() const { return qBound(0, store.value("app/bigScreen", 1).toInt(), 2); }
    void setStartBigScreen(int when) { store.setValue("app/bigScreen", when); }
    /** Of the full-screen UI's places: a bigscreen::View. */
    int bigScreenView(int place) const { return qBound(0, store.value(QString("app/bigScreenView%1").arg(place), 0).toInt(), 2); }
    void setBigScreenView(int place, int view) { store.setValue(QString("app/bigScreenView%1").arg(place), view); }
    /** A bigscreen::Tab. */
    int bigScreenTab() const { return qBound(0, store.value("app/bigScreenTab", 0).toInt(), 3); }
    void setBigScreenTab(int tab) { store.setValue("app/bigScreenTab", tab); }
    /** Days between checks for updates; 0: never. */
    int updateDays() const { return qMax(0, store.value("app/updateDays", 7).toInt()); }
    void setUpdateDays(int days) { store.setValue("app/updateDays", days); }
    QDateTime lastUpdateCheck() const { return store.value("app/lastUpdateCheck").toDateTime(); }
    void setLastUpdateCheck(const QDateTime& time) { store.setValue("app/lastUpdateCheck", time); }

    // Defaults as on Android, except for full screen and the pause with another window in front.
    QString filter() const { return store.value("video/filter", "hd").toString(); }
    void setFilter(const QString& filter) { store.setValue("video/filter", filter); }
    /** Of a system (its database name); empty: the general one. */
    QString systemFilter(const QString& system) const { return store.value("video/filters/" + system).toString(); }
    void setSystemFilter(const QString& system, const QString& filter) { setOwn("video/filters/", system, filter); }
    void clearSystemFilters() { store.remove("video/filters"); }
    /** For all systems, or as the own one of any. */
    bool usesHd() {
        store.beginGroup("video/filters");
        const auto systems = store.childKeys();
        store.endGroup();
        return filter() == "hd" || std::ranges::any_of(systems, [this](const QString& system) { return systemFilter(system) == "hd"; });
    }
    /** One of coreoptions::RESOLUTIONS, for the systems without one of their own. */
    QString resolution() const { return store.value("video/resolution", lemuroid::coreoptions::RESOLUTIONS.front()).toString(); }
    void setResolution(const QString& resolution) { store.setValue("video/resolution", resolution); }
    /** 0 (low) to 2 (high): how much work HD mode gives the graphics card. */
    int hdQuality() const { return qBound(0, store.value("video/hdQuality", 2).toInt(), 2); }
    void setHdQuality(int quality) { store.setValue("video/hdQuality", quality); }
    /** Those that can be drawn with it; the rest, with OpenGL. One that isn't here is Automatic. */
    GraphicsApi graphicsApi() const {
        const auto api = GraphicsApi(store.value("video/graphicsApi").toInt());
        return hasGraphicsApi(api) ? api : GraphicsApi::Automatic;
    }
    void setGraphicsApi(GraphicsApi api) { store.setValue("video/graphicsApi", int(api)); }
    /** The graphics card that the others use, by its name; empty: the fastest one, or on battery the one that saves it. */
    QString graphicsCard() const { return store.value("video/graphicsCard").toString(); }
    void setGraphicsCard(const QString& name) { setOwn("video/", "graphicsCard", name); }
    /** The picture's colors around it. */
    bool immersive() const { return store.value("video/immersive", false).toBool(); }
    void setImmersive(bool on) { store.setValue("video/immersive", on); }
    /** What DS games call the player; empty: the console's own. */
    QString dsUsername() const { return store.value("games/dsUsername").toString(); }
    void setDsUsername(const QString& name) { setOwn("games/", "dsUsername", name); }
    /** Google Drive, around each game and when the app starts. */
    bool autoSync() const { return store.value("sync/auto", true).toBool(); }
    void setAutoSync(bool on) { store.setValue("sync/auto", on); }
    /** The systems (their database names) whose states go to Google Drive too. */
    QStringList syncedStates() const { return store.contains("sync/states") ? store.value("sync/states").toStringList() : systemsWithStates(false); }
    void setSyncedStates(const QStringList& systems) { store.setValue("sync/states", systems); }
    bool startFullscreen() const { return store.value("video/fullscreen", true).toBool(); }
    void setStartFullscreen(bool on) { store.setValue("video/fullscreen", on); }
    /** PlaySettings::Fps. */
    int fpsMode() const { return qBound(0, store.value("video/fpsMode", 0).toInt(), 2); }
    void setFpsMode(int mode) { store.setValue("video/fpsMode", mode); }
    bool fpsOnRight() const { return store.value("video/fpsOnRight", true).toBool(); }
    void setFpsOnRight(bool on) { store.setValue("video/fpsOnRight", on); }
    /** 0: automatic. */
    int maxFps() const { return qMax(0, store.value("video/maxFps", 0).toInt()); }
    void setMaxFps(int fps) { store.setValue("video/maxFps", fps); }
    bool pauseInBackground() const { return store.value("video/pauseInBackground", false).toBool(); }
    void setPauseInBackground(bool on) { store.setValue("video/pauseInBackground", on); }
    /** 0 to 100. */
    int volume() const { return qBound(0, store.value("audio/volume", 50).toInt(), 100); }
    void setVolume(int volume) { store.setValue("audio/volume", volume); }
    /** See chooseMicrophone(). */
    QString microphone() const { return store.value("audio/microphone", QString::fromStdString(DEFAULT_MICROPHONE)).toString(); }
    void setMicrophone(const QString& name) { store.setValue("audio/microphone", name); }

    /** By default in the user's pictures. */
    QString screenshots() const {
        const auto chosen = store.value("app/screenshots").toString();
        return chosen.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) + "/Screenshots/" + QCoreApplication::applicationName() : chosen;
    }
    /** Empty: the default one. */
    void setScreenshots(const QString& folder) { setOwn("app/", "screenshots", folder); }

    int fastForwardSpeed() const { return qBound(2, store.value("play/fastForwardSpeed", 4).toInt(), 8); }
    void setFastForwardSpeed(int speed) { store.setValue("play/fastForwardSpeed", speed); }
    /** "normal", "lower" or "mute". */
    QString fastForwardSound() const { return store.value("play/fastForwardSound", "lower").toString(); }
    void setFastForwardSound(const QString& sound) { store.setValue("play/fastForwardSound", sound); }
    /** 0 to 100, for "lower". */
    int fastForwardVolume() const { return qBound(0, store.value("play/fastForwardVolume", 20).toInt(), 100); }
    void setFastForwardVolume(int volume) { store.setValue("play/fastForwardVolume", volume); }
    bool autoSave() const { return store.value("play/autoSave", true).toBool(); }
    void setAutoSave(bool on) { store.setValue("play/autoSave", on); }
    int autoSaveMinutes() const { return qMax(0, store.value("play/autoSaveMinutes", 30).toInt()); }
    void setAutoSaveMinutes(int minutes) { store.setValue("play/autoSaveMinutes", minutes); }
    bool rumble() const { return store.value("play/rumble", true).toBool(); }
    void setRumble(bool on) { store.setValue("play/rumble", on); }
    /** 0 to 100. */
    int rumbleStrength() const { return qBound(0, store.value("play/rumbleStrength", 50).toInt(), 100); }
    void setRumbleStrength(int strength) { store.setValue("play/rumbleStrength", strength); }
    /** Shown when the screen is touched; with these buttons of the app. */
    bool touchControls() const { return store.value("touch/shown", true).toBool(); }
    void setTouchControls(bool on) { store.setValue("touch/shown", on); }
    bool touchFastForward() const { return store.value("touch/fastForward", true).toBool(); }
    void setTouchFastForward(bool on) { store.setValue("touch/fastForward", on); }
    bool touchTurbo() const { return store.value("touch/turbo", true).toBool(); }
    void setTouchTurbo(bool on) { store.setValue("touch/turbo", on); }
    /** Of touch::preferenceKey(). */
    lemuroid::touch::Settings touchPlace(const QString& key) const {
        const auto own = lemuroid::touch::decode(store.value("touch/places/" + key).toString().toStdString());
        return own.value_or(lemuroid::touch::defaultSettings(0, 0, 0));
    }
    void setTouchPlace(const QString& key, const lemuroid::touch::Settings& place) {
        const bool usual = place == lemuroid::touch::defaultSettings(0, 0, 0);
        setOwn("touch/places/", key, usual ? QString() : QString::fromStdString(lemuroid::touch::encode(place)));
    }
    /** Of a game, by its file's name (see Player::turboChanged). */
    QString turbo(const QString& fileName) const { return store.value("turbo/" + fileName).toString(); }
    void setTurbo(const QString& fileName, const QString& buttons) {
        setOwn("turbo/", fileName, buttons);
    }

    /** What the player needs of all this. */
    PlaySettings play() {
        PlaySettings result;
        const auto withQuality = [this](const QString& id) { return VideoFilter {id.toStdString(), lemuroid::video::HdQuality(hdQuality())}; };
        result.filter = withQuality(filter());
        store.beginGroup("video/filters");
        const auto systems = store.childKeys();
        store.endGroup();
        for (const auto& system : systems) result.systemFilters[system.toStdString()] = withQuality(systemFilter(system));
        result.maxFps = unsigned(maxFps());
        result.volume = float(volume()) / 100;
        const auto sound = fastForwardSound();
        result.fastForwardVolume = sound == "mute" ? 0.0f : sound == "lower" ? float(fastForwardVolume()) / 100 : 1.0f;
        result.fastForwardSpeed = unsigned(fastForwardSpeed());
        result.rumble = rumble() ? float(rumbleStrength()) / 100 : 0;
        result.autoSave = {autoSave(), autoSaveMinutes()};
        result.fps = PlaySettings::Fps(fpsMode());
        result.fpsOnRight = fpsOnRight();
        result.immersive = immersive();
        result.screenshots = screenshots().toStdString();
        result.touch = {touchControls(), touchFastForward(), touchTurbo(), {}};
        store.beginGroup("touch/places");
        const auto places = store.childKeys();
        store.endGroup();
        for (const auto& key : places) result.touch.places[key.toStdString()] = touchPlace(key);
        return result;
    }

    /** Everything as it came, except the games folders and the window. */
    void reset() {
        const auto folders = gameFolders();
        const bool setup = setupDone();
        const auto window = windowGeometry(), sizes = splitter();
        store.clear();
        if (!folders.isEmpty()) setGameFolders(folders);
        setSetupDone(setup);
        setWindowGeometry(window);
        setSplitter(sizes);
    }

    /** Core settings, under the same keys as on Android, and the resolution for all systems. */
    std::vector<lemuroid::coreoptions::StoredValue> coreChoices() {
        std::vector<lemuroid::coreoptions::StoredValue> choices {{lemuroid::coreoptions::RESOLUTION, resolution().toStdString()}};
        store.beginGroup("cores");
        for (const auto& key : store.childKeys()) {
            choices.push_back({key.toStdString(), store.value(key).toString().toStdString()});
        }
        store.endGroup();
        return choices;
    }
    QString coreChoice(const QString& key) const { return store.value("cores/" + key).toString(); }
    void setCoreChoice(const QString& key, const QString& value) { store.setValue("cores/" + key, value); }
    void clearCoreChoice(const QString& key) { store.remove("cores/" + key); }

    Bindings keyboard() const { return bindings("controls/keyboard/", defaultKeys()); }
    void setKeyboard(const Bindings& keys) { setBindings("controls/keyboard/", keys, defaultKeys()); }
    Bindings gamepad(const QString& id) const { return bindings("controls/gamepad-" + id + '/', defaultButtons()); }
    void setGamepad(const QString& id, const Bindings& buttons) { setBindings("controls/gamepad-" + id + '/', buttons, defaultButtons()); }
    /** Empty: by the gamepad (see ControlsConfig::icons). */
    QString buttonIcons() const { return store.value("controls/buttonIcons").toString(); }
    void setButtonIcons(const QString& style) { setOwn("controls/", "buttonIcons", style); }
    int keyboardPlayer() const { return qBound(-1, store.value("controls/keyboardPlayer", 0).toInt(), 3); }
    void setKeyboardPlayer(int player) { store.setValue("controls/keyboardPlayer", player); }
    /** Of a gamepad (Controls::Gamepad::key), or KEYBOARD_PLAYER and a keyboard's id; nothing: not chosen. */
    std::optional<int> playerOf(const QString& id) const {
        const auto value = store.value("players/" + id);
        return value.isValid() ? std::optional(qBound(-1, value.toInt(), 3)) : std::nullopt;
    }
    void setPlayerOf(const QString& id, std::optional<int> player) {
        if (player) store.setValue("players/" + id, *player);
        else store.remove("players/" + id);
    }
    std::map<QString, int> players() {
        std::map<QString, int> all;
        store.beginGroup("players");
        const auto ids = store.childKeys();
        store.endGroup();
        for (const auto& id : ids) all[id] = *playerOf(id);
        return all;
    }
    ControlsConfig controls() {
        ControlsConfig config;
        config.keyboard = keyboard();
        config.keyboardPlayer = keyboardPlayer();
        config.icons = buttonIcons().toStdString();
        for (const auto& [id, player] : players()) config.players[id.toStdString()] = player;
        store.beginGroup("controls");
        const auto groups = store.childGroups();
        store.endGroup();
        const QString prefix = "gamepad-";
        for (const auto& group : groups) {
            if (group.startsWith(prefix)) config.gamepads[group.mid(prefix.size()).toStdString()] = gamepad(group.mid(prefix.size()));
        }
        return config;
    }

    QByteArray windowGeometry() const { return store.value("window/geometry").toByteArray(); }
    void setWindowGeometry(const QByteArray& geometry) { store.setValue("window/geometry", geometry); }
    QByteArray splitter() const { return store.value("window/splitter").toByteArray(); }
    void setSplitter(const QByteArray& state) { store.setValue("window/splitter", state); }

    /** Now, not in a moment. */
    void save() { store.sync(); }

private:
    /** A system without artwork of its own, where that isn't the default. */
    static constexpr const char* GENERAL = "general";

    /** Something of a system's or a game's; empty: nothing of its own. */
    void setOwn(const QString& group, const QString& name, const QString& value) {
        if (value.isEmpty()) store.remove(group + name);
        else store.setValue(group + name, value);
    }
    /** Only what isn't the default is kept, so better defaults reach everyone. */
    Bindings bindings(const QString& group, const Bindings& defaults) const {
        auto result = defaults;
        for (int i = 0; i < ACTIONS; i++) {
            const auto key = group + actionId(Action(i));
            if (store.contains(key)) result.codes[size_t(i)] = decodeCodes(store.value(key).toString().toStdString());
        }
        return result;
    }
    void setBindings(const QString& group, const Bindings& chosen, const Bindings& defaults) {
        for (int i = 0; i < ACTIONS; i++) {
            const auto key = group + actionId(Action(i));
            const auto& codes = chosen.of(Action(i));
            if (codes == defaults.of(Action(i))) store.remove(key);
            else store.setValue(key, QString::fromStdString(encodeCodes(codes)));
        }
    }

    QSettings store;
};

} // namespace app
