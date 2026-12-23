// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QDialog>

#include "datafolder.h"

namespace app {

/** What this app is, with its licence and credits. */
class AboutDialog : public QDialog {
    Q_OBJECT

public:
    explicit AboutDialog(QWidget* parent);

private:
    void showLicense();
    void showCredits();
};

/** Every console the app plays, and the core that emulates it. */
void showSystems(QWidget* parent, const DataFolder& data);

} // namespace app
