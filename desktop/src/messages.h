// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QFrame>
#include <QStringList>

namespace app {

/** A warning in a page: red, with its icon, as on Android. */
QFrame* warningBox(const QString& text);
/** Yellow: something to know, with nothing to lose. */
QFrame* cautionBox(const QString& text);

/** Tells that something went wrong. */
void warn(QWidget* parent, const QString& text);

/** Asks which of [actions]: its number, or -1 for none of them ([none]: what that button says). */
int choose(QWidget* parent, const QString& title, const QString& text, const QStringList& actions, const QString& none);

/** Asks before something that can't be undone. [action]: what its button says. [warning]: under the text, in red. */
bool confirm(QWidget* parent, const QString& title, const QString& text, const QString& action, const QString& warning = {});

} // namespace app
