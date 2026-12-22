// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QDialog>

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

} // namespace app
