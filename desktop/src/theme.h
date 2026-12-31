// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QColor>
#include <QIcon>
#include <QImage>
#include <QString>

#include <functional>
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
    /** The accent colour's hue behind everything. Never on black. */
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
/** Of that one. */
QColor systemAccentSample();
/** The one that's used for the setting [chosen]: "system", or one of accentColors(). */
QString accentInUse(const QString& chosen);

/** Again when the system's change (QStyleHints::colorSchemeChanged). */
void applyTheme(const Look& look);

/**
 * Background tint, as Windows 11's own windows have it and the same on Android (tintedBackground() in MainActivity.kt): [window] with the
 * accent's hue where the tint is the strongest, and as bright as before.
 */
QRgb tintOf(QRgb window, QRgb accent);
/** A window's or panel's color away from the tint: a little darker on dark, where gray looks lighter than a color that's as bright. */
QRgb besideTint(QRgb color);
/** How much of tintOf() there is at a place, from 0 to 1 across and down: a wide soft area, left of the middle. */
float tintAt(float x, float y);
/** From [window], as besideTint() has it, to [most] by tintAt(), with noise that hides the bands that so few colors so far apart would make. */
QImage tintPicture(const QSize& size, QRgb window, QRgb most);
/** The tint of the app's windows, under what they show; none without Look::tint or on black. */
void paintTint(QPainter& painter, const QWidget& window);

/** Of a warning's box, or a caution's: something to know, with nothing to lose. The same on Android (WarningBox.kt). */
struct WarningColors {
    QRgb fill, line, text, icon;
};
WarningColors warningColors(bool caution = false);

/**
 * Looks whether the system's accent color, and on Linux dark or light, are still the ones applyTheme() found: if not, [changed].
 * On Linux it's the desktop's portal that says, as for other apps (our Qt has no D-Bus): it answers later, or within [wait] milliseconds.
 */
void askSystemLook(QObject* owner, const std::function<void()>& changed, int wait = 0);

/** A picture whose colours don't matter, only how solid each point is, in this one. */
QImage tinted(const QImage& mask, const QColor& color);

/** One of resources/icons, always in the colour of the text around it. */
QIcon icon(const QString& name);

} // namespace app
