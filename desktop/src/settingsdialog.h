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
#include "settingdata.h"
#include "settings.h"

class QCheckBox;
class QComboBox;
class QListWidget;
class QLabel;
class QPushButton;
class QStackedWidget;
class QTimer;
class QTreeWidget;
class QVBoxLayout;

namespace app {

class Card;
class Drive;
class ActivityView;

/** The settings. Each change is kept at once; the signals tell the parts that show it now. */
class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    SettingsDialog(Settings& settings, const DataFolder& data, Drive& drive, const std::vector<Controls::Gamepad>& gamepads,
                   const lemuroid::catalog::GameSystem* playing, bool hasTouch, QWidget* parent);

    /** Goes to their page. */
    void showControls();
    void showCores();
    void showAbout();
    /** At the bottom, as in the main window. Empty: nothing goes on. [all]: 0 when it isn't known. */
    void showActivity(const QString& text, int done, int all);
    /** For a moment, when nothing goes on. */
    void mention(const QString& text);
    /** Those in their folder now. */
    void updateBios();
    /** The BIOS list has colours of the theme. */
    void changeEvent(QEvent* event) override;

signals:
    /** Before it's shown. */
    void controlsMade(ControlsPage* controls);
    void foldersChanged();
    void lookForGames();
    void checkBios();
    void runSetup();
    void coversChanged();
    void downloadAllCovers();
    void controllerChanged(const QString& key, const QString& name);
    void chooseSaves(bool zip);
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
    /** The one for all systems. */
    void resolutionChanged();
    /** [value]: the core's. */
    void coreOptionChanged(const QString& coreId, const QString& key, const QString& value);

private:
    void openPage(int row);
    QWidget* generalPage();
    QWidget* libraryPage();
    QWidget* gamesPage();
    QWidget* controlsPage();
    QWidget* rumblePage();
    QWidget* touchPage();
    QWidget* videoPage();
    QWidget* bySystemPage();
    QWidget* coresPage();
    QWidget* biosPage();
    QWidget* drivePage();
    QWidget* advancedPage();
    QWidget* helpPage();
    QWidget* aboutPage();
    QWidget* percentage(int value, const std::function<void(int)>& change);
    QWidget* steps(const QStringList& names, int value, const std::function<void(int)>& change);
    QComboBox* choice(const std::vector<std::pair<QVariant, QString>>& all, const QVariant& now, const std::function<void(const QVariant&)>& change);
    QComboBox* graphicsCardChoice();
    QCheckBox* check(const QString& name, bool on, const std::function<void(bool)>& change);
    void addShaderCache(const std::string& coreId, QCheckBox* on, Card* card);
    void showSystem(const lemuroid::catalog::GameSystem& system, QVBoxLayout* page);
    /** Its core's settings as they came. */
    void resetSystem(const lemuroid::catalog::GameSystem& system);

    QStackedWidget* pages;
    QLabel* activity;
    ActivityView* activityView;
    QTimer* mentioned;
    /** What makes each page, until it's opened. */
    std::vector<QWidget* (SettingsDialog::*)()> unmade;
    Settings& settings;
    QTreeWidget* biosTree = nullptr;
    QPushButton* biosRefresh = nullptr;
    const DataFolder& data;
    Drive& drive;
    const std::vector<Controls::Gamepad>& gamepads;
    /** Of the game that is open, or null. */
    const lemuroid::catalog::GameSystem* playing;
    /** The computer has a touch screen. */
    const bool hasTouch;
    QListWidget* names;
    int controlsRow = 0, driveRow = 0, coresRow = 0;
};

} // namespace app
