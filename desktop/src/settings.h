// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QByteArray>
#include <QSettings>
#include <QStringList>

#include <vector>

#include "coreoptions/coreoptions.h"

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
    bool startFullscreen() const { return store.value("video/fullscreen", false).toBool(); }
    void setStartFullscreen(bool on) { store.setValue("video/fullscreen", on); }
    bool showFps() const { return store.value("video/fps", false).toBool(); }
    void setShowFps(bool on) { store.setValue("video/fps", on); }
    bool pauseInBackground() const { return store.value("video/pauseInBackground", true).toBool(); }
    void setPauseInBackground(bool on) { store.setValue("video/pauseInBackground", on); }
    /** 0 to 100. */
    int volume() const { return qBound(0, store.value("audio/volume", 100).toInt(), 100); }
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

    QByteArray windowGeometry() const { return store.value("window/geometry").toByteArray(); }
    void setWindowGeometry(const QByteArray& geometry) { store.setValue("window/geometry", geometry); }
    QByteArray splitter() const { return store.value("window/splitter").toByteArray(); }
    void setSplitter(const QByteArray& state) { store.setValue("window/splitter", state); }

    /** Now, not in a moment. */
    void save() { store.sync(); }

private:
    QSettings store;
};

} // namespace app
