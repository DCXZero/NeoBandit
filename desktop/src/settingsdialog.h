// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QDialog>
#include <QVariant>

#include <functional>
#include <utility>
#include <vector>

#include "controlspage.h"
#include "datafolder.h"
#include "settings.h"

class QCheckBox;
class QComboBox;
class QListWidget;
class QVBoxLayout;

namespace app {

class Card;
class Drive;

/** Video filters: what's stored and its name. */
const std::vector<std::pair<QString, QString>>& videoFilters();
/** Their names, from 0 (low). */
const QStringList& hdQualities();
/** By PlaySettings::Fps. */
const QStringList& fpsModes();

/** The settings. Each change is kept at once; the signals tell the parts that show it now. */
class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    SettingsDialog(Settings& settings, const DataFolder& data, Drive& drive, const std::vector<Controls::Gamepad>& gamepads,
                   const lemuroid::catalog::GameSystem* playing, bool hasTouch, QWidget* parent);

    ControlsPage& controls() { return *controlsPage; }
    /** Goes to their page. */
    void showControls();

signals:
    void foldersChanged();
    void coversChanged();
    void downloadAllCovers();
    void importCovers();
    void downloadAllCheats();
    /** What the game that runs uses. */
    void playChanged();
    void themeChanged();
    void checkForUpdates();
    void linkDrive();
    void syncDrive();
    void resetAll();
    /** [value]: empty when it went back to its default. */
    void coreOptionChanged(const QString& coreId, const QString& key, const QString& value);

private:
    QWidget* generalPage();
    QWidget* libraryPage();
    QWidget* gamesPage();
    QWidget* videoPage();
    QWidget* bySystemPage();
    QWidget* coresPage();
    QWidget* biosPage();
    QWidget* drivePage();
    QWidget* percentage(int value, const std::function<void(int)>& change);
    QComboBox* choice(const std::vector<std::pair<QVariant, QString>>& all, const QVariant& now, const std::function<void(const QVariant&)>& change);
    QComboBox* graphicsCardChoice();
    QCheckBox* check(const QString& name, bool on, const std::function<void(bool)>& change);
    /** The video filters made for the console's own resolution, once it's raised: asks for another. */
    void askForFilter(const std::string& coreId);
    void addShaderCache(const std::string& coreId, QCheckBox* on, Card* card);
    void showSystem(const lemuroid::catalog::GameSystem& system, QVBoxLayout* page);
    /** Its core's settings as they came. */
    void resetSystem(const lemuroid::catalog::GameSystem& system);

    Settings& settings;
    const DataFolder& data;
    Drive& drive;
    ControlsPage* controlsPage;
    /** Of the game that is open, or null. */
    const lemuroid::catalog::GameSystem* playing;
    /** The computer has a touch screen. */
    const bool hasTouch;
    QListWidget* names;
};

} // namespace app
