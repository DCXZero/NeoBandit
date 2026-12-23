// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QMimeData>
#include <QString>

namespace app {

/**
 * What Windows writes next to the cursor while something is dragged over the app: its own says "Copy".
 * [action]: with %1 where the app's name goes. Nothing on Linux, which has no such text.
 */
void showDropLabel(const QMimeData& dragged, const QString& action);

/** It left, or was dropped: other programs show their own. */
void clearDropLabel();

} // namespace app
