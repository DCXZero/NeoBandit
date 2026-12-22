// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QIcon>
#include <QString>

namespace app {

/** The whole app's colours. [theme]: "system", "dark" or "light". Again when the system's change (QStyleHints::colorSchemeChanged). */
void applyTheme(const QString& theme);

/** One of resources/icons, always in the colour of the text around it. */
QIcon icon(const QString& name);

} // namespace app
