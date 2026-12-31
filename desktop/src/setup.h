// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QWidget>

#include <optional>
#include <vector>

#include "library.h"
#include "settingdata.h"
#include "settings.h"

class QAbstractButton;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QVBoxLayout;

namespace app {

/** The first-launch setup, in its order. The same on Android (FirstLaunchSetup.kt), with what only it needs. */
enum class SetupStep { Theme, Games, Filter, Saves, Ready };
constexpr int SETUP_STEPS = 5;

/** [games]: the library's, for the last one. */
struct SetupTexts {
    QString title, text;
};
SetupTexts setupTexts(SetupStep step, const Library& library);

struct SetupTheme {
    QString id, name;
    /** The page, what's on it, and texts. */
    QRgb page, panel, text;
};
const std::vector<SetupTheme>& setupThemes();

struct SetupFilter {
    /** Its picture is setup/<id>.png. */
    QString id, name, about;
};
const std::vector<SetupFilter>& setupFilters();

/** Which systems' games don't start: empty if all of them do. */
QString missingBiosText(const std::vector<NeededBios>& needed);

/** It takes the whole main window, larger in a larger one. The full-screen UI has its own (BigScreen::showSetup). */
class SetupPage : public QWidget {
    Q_OBJECT

public:
    /** [again]: opened by the user, who may leave it from its first step. */
    SetupPage(Settings& settings, const Library& library, bool again);

    void next();
    /** Those of the library's games, once they are known; nothing: they are being looked for. */
    void setBios(const std::optional<std::vector<NeededBios>>& needed);

signals:
    /** [whole]: with its last page, not left from the first one. */
    void finished(bool whole);
    void themeChanged();
    void filterChanged();
    void chooseGames();
    /** [source]: a folder; empty: the user chooses it. */
    void importSaves(const QString& source);
    void showBios();

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void show(SetupStep step);
    void back();
    /** Everything as large as the window has room for. */
    void fit();
    void fitButton(QPushButton& button) const;
    int sized(int size) const { return qRound(size * scale); }
    void fill();
    /** All but what's behind it, as a picture. */
    QPixmap pictured();
    /** From [before], what it showed, to what it shows now. */
    void slide(const QPixmap& before, bool forward);
    void focusFirst();
    QWidget* themes();
    QWidget* filters();
    QWidget* ready();
    /** Next to each other, in the middle. */
    QWidget* row(const std::vector<QWidget*>& all, int space);
    QPushButton* button(const QString& name, bool primary, const std::function<void()>& does);

    Settings& settings;
    const Library& library;
    const bool again;
    SetupStep step = SetupStep::Theme;
    std::optional<std::vector<NeededBios>> needed;
    /** 1: as it's drawn in a window of 960 x 600. */
    qreal scale = 0;
    QLabel *picture, *name, *title, *about;
    QHBoxLayout* top;
    QVBoxLayout *layout, *middle;
    QWidget *page, *content = nullptr, *dots;
    /** Over all of it, while one step goes and the next comes. */
    QWidget* moving = nullptr;
    /** Gets the focus. */
    QAbstractButton* first = nullptr;
    QPushButton *backButton, *nextButton;
};

} // namespace app
