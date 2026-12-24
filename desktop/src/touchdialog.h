// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QDialog>

#include "catalog/catalog.h"
#include "touch/touchsettings.h"

namespace app {

class Settings;

inline constexpr const char* EDIT_TOUCH = "Edit touch controls";

/** The size and place of the touch controls, seen in the game behind as they change. */
class TouchDialog : public QDialog {
    Q_OBJECT

public:
    TouchDialog(Settings& settings, const lemuroid::catalog::ControllerConfig& controller, lemuroid::touch::Orientation orientation, bool fastForwards, QWidget* parent);

signals:
    void changed();

private:
    Settings& settings;
    const QString key;
    lemuroid::touch::Settings now;
};

} // namespace app
