// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QDialog>

#include "datafolder.h"
#include "settings.h"

class QListWidget;
class QVBoxLayout;

namespace app {

/** What each key does, for the help window and the settings. */
extern const char* const KEYS_HELP;

/** Video filters: what's stored and its name. */
const std::vector<std::pair<QString, QString>>& videoFilters();

/** The settings. Each change is kept at once; the signals tell the parts that show it now. */
class SettingsDialog : public QDialog {
    Q_OBJECT

public:
    SettingsDialog(Settings& settings, const DataFolder& data, QWidget* parent);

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
    QWidget* controlsPage();
    void showSystem(const lemuroid::catalog::GameSystem& system, QVBoxLayout* page);

    Settings& settings;
    const DataFolder& data;
};

} // namespace app
