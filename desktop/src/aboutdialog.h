// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QPixmap>

#include "card.h"
#include "datafolder.h"

namespace app {

/** The settings' page with what this app is, its licence and credits: it fills all the room there. */
class AboutPage : public Card {
public:
    AboutPage();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void showLicenses();
    void showCredits();

    /** Its background, as big as the page was the last time. */
    QPixmap art;
    bool isDark = false;
};

constexpr const char* PROBLEMS_PAGE = "https://github.com/DCXZero/NeoBandit/issues";
constexpr const char* WEBSITE = "https://dcxzero.github.io/NeoBandit/";

/** The file with the licences of everything else in the app, next to it. */
QString othersLicenses();

/** Every console the app plays, and the core that emulates it. */
void showSystems(QWidget* parent, const DataFolder& data);

} // namespace app
