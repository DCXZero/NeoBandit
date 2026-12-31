// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QDialog>
#include <QPixmap>

#include "datafolder.h"

class QHBoxLayout;

namespace app {

/** What this app is, and its credits. */
class AboutPage : public QWidget {
public:
    AboutPage();

    /** After its own, at the end of their row. */
    void addButton(QWidget* button);

private:
    void showCredits();

    QHBoxLayout* bottom;
};

/** The same, in a window, with its art behind it. */
class AboutDialog : public QDialog {
public:
    explicit AboutDialog(QWidget* parent);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    /** As big as the window was the last time. */
    QPixmap art;
    bool isDark = false;
};

/** The app's page. */
constexpr const char* PROJECT_PAGE = "https://github.com/DCXZero/NeoBandit";
constexpr const char* PROBLEMS_PAGE = "https://github.com/DCXZero/NeoBandit/issues";
constexpr const char* WEBSITE = "https://dcxzero.github.io/NeoBandit/";
constexpr const char* WIKI = "https://dcxzero.github.io/NeoBandit/wiki/";

/** What there is in it. */
constexpr const char* LICENSE_KINDS = "GPL, LGPL, MPL, Apache, MIT, BSD, zlib";

/** The file with the licences of everything else in the app, next to it. */
QString othersLicenses();

/** This app's, and those. */
void showLicenses(QWidget* parent);

/** Every console the app plays, and the core that emulates it. */
void showSystems(QWidget* parent, const DataFolder& data);

} // namespace app
