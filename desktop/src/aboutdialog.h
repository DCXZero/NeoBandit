// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QDialog>
#include <QPixmap>

#include "card.h"
#include "datafolder.h"

class QHBoxLayout;

namespace app {

/** What this app is, with its licence and credits. */
class AboutPage : public QWidget {
public:
    AboutPage();

    /** After its own, at the end of their row. */
    void addButton(QWidget* button);

private:
    void showLicense();
    void showCredits();

    QHBoxLayout* bottom;
};

/** What's behind it: all over a widget, whatever its shape. */
class AboutArt {
public:
    /** [round]: the widget's corners. */
    void paint(QWidget& widget, qreal round = 0);

private:
    /** As big as the widget was the last time. */
    QPixmap picture;
    bool isDark = false;
};

/** The same, in a window. */
class AboutDialog : public QDialog {
public:
    explicit AboutDialog(QWidget* parent);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    AboutArt art;
};

/** And among the settings. */
class AboutCard : public Card {
public:
    AboutCard();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    AboutArt art;
};

/** The app's page. */
constexpr const char* PROJECT_PAGE = "https://github.com/DCXZero/NeoBandit";
constexpr const char* PROBLEMS_PAGE = "https://github.com/DCXZero/NeoBandit/issues";
constexpr const char* WEBSITE = "https://dcxzero.github.io/NeoBandit/";
constexpr const char* WIKI = "https://dcxzero.github.io/NeoBandit/wiki/";

/** Of the About pages, under the app's name. */
QString versionLine();

/** The version and the system, for who is told of a problem. */
QString versionReport();

/** The file with the licences of everything else in the app, next to it. */
QString othersLicenses();

/** Every console the app plays, and the core that emulates it. */
void showSystems(QWidget* parent, const DataFolder& data);

} // namespace app
