// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QColor>
#include <QIcon>
#include <QImage>
#include <QString>

#include <vector>

class QPainter;
class QWidget;

namespace app {

/** The whole app's colours. */
struct Look {
    /** "system", "light", "dark" or "black" (for OLED screens). */
    QString theme;
    /** Of what's chosen or on: "system", or one of accentColors(). */
    QString color;
    /** The accent colour's light behind everything. Never on black. */
    bool tint = false;
};

struct AccentColor {
    QString id, name;
    QColor sample;
};
/** The app's own, and the same ones as on Android. */
std::vector<AccentColor> accentColors();
/** The system has one, so "system" is a choice. */
bool systemHasAccent();
/** The one that's used for the setting [chosen]: "system", or one of accentColors(). */
QString accentInUse(const QString& chosen);

/** Again when the system's change (QStyleHints::colorSchemeChanged). */
void applyTheme(const Look& look);

/** Of the accent colour's light behind both UIs. */
inline float glowStrength(bool dark) { return dark ? 0.17f : 0.12f; }
/** The accent colour's light in the corners of the app's windows, as on Android. Under what they show; none without Look::tint or on black. */
void paintGlow(QPainter& painter, const QWidget& window);

/** The system's accent colour is in use, and isn't the one applyTheme() found any more. */
bool accentChanged();

/** A picture whose colours don't matter, only how solid each point is, in this one. */
QImage tinted(const QImage& mask, const QColor& color);

/** One of resources/icons, always in the colour of the text around it. */
QIcon icon(const QString& name);

} // namespace app
