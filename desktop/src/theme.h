// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QColor>
#include <QIcon>
#include <QString>

#include <vector>

namespace app {

/** The whole app's colours. */
struct Look {
    /** "system", "dark" or "light". */
    QString theme;
    /** Of what's chosen or on: "system", or one of accentColors(). */
    QString color;
    /** Black backgrounds when it's dark. */
    bool pureBlack = false;
};

struct AccentColor {
    QString id, name;
    QColor sample;
};
/** The app's own, and the same ones as on Android. */
std::vector<AccentColor> accentColors();
/** The system has one, so "system" is a choice. */
bool systemHasAccent();

/** Again when the system's change (QStyleHints::colorSchemeChanged). */
void applyTheme(const Look& look);

/** The system's accent colour is in use, and isn't the one applyTheme() found any more. */
bool accentChanged();

/** One of resources/icons, always in the colour of the text around it. */
QIcon icon(const QString& name);

} // namespace app
