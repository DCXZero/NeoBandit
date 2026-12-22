// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QByteArray>
#include <QSettings>
#include <QStringList>

#include <vector>

#include "bindings.h"
#include "coreoptions/coreoptions.h"
#include "session.h"

namespace app {

/** The user's choices, in settings.ini in the app's folder. Only for the window's thread. */
class Settings {
public:
    explicit Settings(const QString& file) : store(file, QSettings::IniFormat) {}

    QStringList gameFolders() const { return store.value("library/folders").toStringList(); }
    void setGameFolders(const QStringList& folders) { store.setValue("library/folders", folders); }
    bool downloadCovers() const { return store.value("library/covers", true).toBool(); }
    void setDownloadCovers(bool on) { store.setValue("library/covers", on); }
    int coverSize() const { return qBound(100, store.value("library/coverSize", 160).toInt(), 280); }
    void setCoverSize(int size) { store.setValue("library/coverSize", size); }

    QString filter() const { return store.value("video/filter", "auto").toString(); }
    void setFilter(const QString& filter) { store.setValue("video/filter", filter); }
    /** 0 (low) to 2 (high): how much work HD mode gives the graphics card. */
    int hdQuality() const { return qBound(0, store.value("video/hdQuality", 2).toInt(), 2); }
    void setHdQuality(int quality) { store.setValue("video/hdQuality", quality); }
    VideoFilter videoFilter() const { return {filter().toStdString(), lemuroid::video::HdQuality(hdQuality())}; }
    bool startFullscreen() const { return store.value("video/fullscreen", true).toBool(); }
    void setStartFullscreen(bool on) { store.setValue("video/fullscreen", on); }
    bool showFps() const { return store.value("video/fps", false).toBool(); }
    void setShowFps(bool on) { store.setValue("video/fps", on); }
    bool pauseInBackground() const { return store.value("video/pauseInBackground", false).toBool(); }
    void setPauseInBackground(bool on) { store.setValue("video/pauseInBackground", on); }
    /** 0 to 100. */
    int volume() const { return qBound(0, store.value("audio/volume", 50).toInt(), 100); }
    void setVolume(int volume) { store.setValue("audio/volume", volume); }

    /** Core settings, under the same keys as on Android. */
    std::vector<lemuroid::coreoptions::StoredValue> coreChoices() {
        std::vector<lemuroid::coreoptions::StoredValue> choices;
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
    int keyboardPlayer() const { return qBound(0, store.value("controls/keyboardPlayer", 0).toInt(), 3); }
    void setKeyboardPlayer(int player) { store.setValue("controls/keyboardPlayer", player); }
    ControlsConfig controls() {
        ControlsConfig config;
        config.keyboard = keyboard();
        config.keyboardPlayer = keyboardPlayer();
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
