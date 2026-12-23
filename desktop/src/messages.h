// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QFrame>

namespace app {

/** A warning in a page: red, with its icon, as on Android. */
QFrame* warningBox(const QString& text);

/** Tells that something went wrong. */
void warn(QWidget* parent, const QString& text);

/** Asks before something that can't be undone. [action]: what its button says. */
bool confirm(QWidget* parent, const QString& title, const QString& text, const QString& action);

} // namespace app
