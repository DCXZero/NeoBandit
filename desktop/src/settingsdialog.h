// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QDialog>

#include "controlspage.h"
#include "datafolder.h"
#include "settings.h"

class QListWidget;
class QVBoxLayout;

namespace app {

/** Video filters: what's stored and its name. */
const std::vector<std::pair<QString, QString>>& videoFilters();
/** Their names, from 0 (low). */
const QStringList& hdQualities();

/** The settings. Each change is kept at once; the signals tell the parts that show it now. */
class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    SettingsDialog(Settings& settings, const DataFolder& data, const std::vector<Controls::Gamepad>& gamepads, QWidget* parent);

    ControlsPage& controls() { return *controlsPage; }

signals:
    void foldersChanged();
    void coversChanged();
    void filterChanged();
    void showFpsChanged();
    void volumeChanged(int volume);
    /** [value]: empty when it went back to its default. */
    void coreOptionChanged(const QString& coreId, const QString& key, const QString& value);

private:
    QWidget* libraryPage();
    QWidget* videoPage();
    QWidget* systemsPage();
    QWidget* biosPage();
    void showSystem(const lemuroid::catalog::GameSystem& system, QVBoxLayout* page);

    Settings& settings;
    const DataFolder& data;
    ControlsPage* controlsPage;
};

} // namespace app
