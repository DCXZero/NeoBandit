// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "settingsdialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QClipboard>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSlider>
#include <QScreen>
#include <QStackedWidget>
#include <QThreadPool>
#include <QTimer>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

#include "coreoptions/coreoptions.h"
#include "saves/saves.h"
#include "aboutdialog.h"
#include "card.h"
#include "covers.h"
#include "drive.h"
#include "keys.h"
#include "loadingbar.h"
#include "messages.h"
#include "microphone.h"
#include "platform_sdl.h"
#include "texts.h"
#include "theme.h"
#include "graphicsapi.h"
#include "translate.h"
#include "updates.h"
#include "versionreport.h"

namespace catalog = lemuroid::catalog;
namespace coreoptions = lemuroid::coreoptions;

namespace app {

namespace {

QString native(const std::string& path) { return QDir::toNativeSeparators(QString::fromStdString(path)); }

/** Wider, a setting would be too far from its name. */
constexpr int PAGE_WIDTH = 720;

/** For how long something that isn't going on is mentioned, in milliseconds. */
constexpr int MENTION = 5000;

/** Its cards, one below another. */
QVBoxLayout* pageLayout(QWidget* page) {
    page->setMaximumWidth(PAGE_WIDTH);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 6, 0);
    layout->setSpacing(12);
    return layout;
}

struct BiosItem : QTreeWidgetItem {
    using QTreeWidgetItem::QTreeWidgetItem;
    BiosFile::State state = BiosFile::State::Found;

    /** The states go from what's needed the most to what's found. */
    bool operator<(const QTreeWidgetItem& other) const override {
        const int column = treeWidget()->sortColumn();
        const auto place = [](BiosFile::State state) { return state == BiosFile::State::Found ? 9 : int(state); };
        if (column == 3) return place(state) < place(static_cast<const BiosItem&>(other).state);
        return QString::localeAwareCompare(text(column), other.text(column)) < 0;
    }
};

/** A button that isn't what Enter does. */
QPushButton* plainButton(const QString& name) {
    auto* button = new QPushButton(name);
    button->setAutoDefault(false);
    return button;
}

} // namespace

SettingsDialog::SettingsDialog(Settings& settings, const DataFolder& data, Drive& drive, const std::vector<Controls::Gamepad>& gamepads,
                               const catalog::GameSystem* playing, bool hasTouch, QWidget* parent)
        : QDialog(parent), settings(settings), data(data), drive(drive), gamepads(gamepads), playing(playing), hasTouch(hasTouch) {
    setWindowTitle(tl("Settings"));
    const auto room = parentWidget()->screen()->availableSize();
    resize(std::min(1160, room.width() - 40), std::min(620, room.height() - 50));
    pages = new QStackedWidget;
    names = new QListWidget;
    names->setObjectName("sidebar");
    names->setFrameShape(QFrame::NoFrame);
    // Its rows are measured before it's shown, and the style makes them taller.
    names->ensurePolished();
    // Each is made when it's opened: all of them at once take a while, most of it for those of every system.
    const auto add = [this](const QString& name, QWidget* (SettingsDialog::*make)(), bool inside = false) {
        names->addItem(inside ? "\u2003" + name : name);
        pages->addWidget(new QWidget);
        unmade.push_back(make);
    };
    // As on Android, with the pages that are inside others there under them.
    add(tl("General"), &SettingsDialog::generalPage);
    add(tl("Library"), &SettingsDialog::libraryPage);
    add("BIOS", &SettingsDialog::biosPage, true);
    add(tl("Video and sound"), &SettingsDialog::videoPage);
    add(tl("Filter and artwork"), &SettingsDialog::bySystemPage, true);
    add(tl("Games"), &SettingsDialog::gamesPage);
    driveRow = names->count();
    if (drive.available()) add(text("settings_title_save_sync"), &SettingsDialog::drivePage, true);
    coresRow = names->count();
    add(tl("Core settings"), &SettingsDialog::coresPage, true);
    controlsRow = names->count();
    add(tl("Controls"), &SettingsDialog::controlsPage);
    add(text("settings_category_advanced"), &SettingsDialog::advancedPage);
    add(tl("Help"), &SettingsDialog::helpPage);
    connect(names, &QListWidget::currentRowChanged, this, &SettingsDialog::openPage);
    names->setFixedWidth(std::max(150, names->sizeHintForColumn(0) + 12));

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    // Enter on a button of the controls would close the window.
    buttons->button(QDialogButtonBox::Close)->setAutoDefault(false);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
    auto* middle = new QHBoxLayout;
    middle->addWidget(names);
    middle->addWidget(pages, 1);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(middle, 1);
    // What goes on in the main window, which is behind this one.
    activity = new QLabel;
    activityView = new ActivityView;
    mentioned = new QTimer(this);
    mentioned->setSingleShot(true);
    connect(mentioned, &QTimer::timeout, this, [this] { activity->clear(); });
    auto* bottom = new QHBoxLayout;
    bottom->setSpacing(10);
    bottom->addWidget(activity);
    bottom->addWidget(activityView);
    bottom->addStretch();
    bottom->addWidget(buttons);
    layout->addLayout(bottom);
    // Last: in its place, as openPage() says.
    names->setCurrentRow(0);
}

void SettingsDialog::showActivity(const QString& text, int done, int all) {
    // Nothing goes on: what was mentioned stays its time.
    activityView->setActivity(text, done, all);
    activity->setVisible(text.isEmpty());
}

void SettingsDialog::mention(const QString& text) {
    activity->setText(text);
    mentioned->start(MENTION);
}

void SettingsDialog::openPage(int row) {
    if (row < 0) return;
    if (const auto make = std::exchange(unmade[size_t(row)], nullptr)) {
        // The style is applied again to all that's in a widget that gets another parent. Big pages are filled once they are in their place.
        auto* page = (this->*make)();
        auto* empty = pages->widget(row);
        pages->insertWidget(row, page);
        delete empty;
        Card::evenOut(*page);
    }
    pages->setCurrentIndex(row);
}

void SettingsDialog::showControls() { names->setCurrentRow(controlsRow); }

void SettingsDialog::showCores() { names->setCurrentRow(coresRow); }

QWidget* SettingsDialog::controlsPage() {
    auto* controls = new ControlsPage(settings, gamepads, playing);
    controls->addTab(tl("Rumble"), rumblePage());
    if (hasTouch) controls->addTab(tl("Touch controls"), touchPage());
    emit controlsMade(controls);
    // It fits, without scrolling, on a 720p screen that isn't enlarged.
    return scrolling(controls);
}

QWidget* SettingsDialog::libraryPage() {
    auto* games = new Card(tl("Games folders"));
    auto* rescanButton = plainButton(tl("Rescan"));
    connect(rescanButton, &QPushButton::clicked, this, &SettingsDialog::lookForGames);
    games->row(text("settings_description_rescan"), rescanButton);
    auto* folders = new QListWidget;
    folders->setObjectName("folders");
    for (const auto& folder : settings.gameFolders()) folders->addItem(QDir::toNativeSeparators(folder));
    // Three of them; most people have one or two.
    folders->ensurePolished();
    folders->setFixedHeight(3 * std::max(folders->sizeHintForRow(0), folders->fontMetrics().height() + 10) + 2 * folders->frameWidth() + 8);
    games->add(folders);
    auto save = [this, folders] {
        QStringList list;
        for (int i = 0; i < folders->count(); i++) list << QDir::fromNativeSeparators(folders->item(i)->text());
        settings.setGameFolders(list);
        emit foldersChanged();
    };
    auto* addButton = new QPushButton(tl("Add folder..."));
    auto* removeButton = new QPushButton(tl("Remove"));
    removeButton->setEnabled(false);
    connect(folders, &QListWidget::currentRowChanged, removeButton, [removeButton](int row) { removeButton->setEnabled(row >= 0); });
    connect(addButton, &QPushButton::clicked, this, [this, folders, save] {
        const auto folder = QFileDialog::getExistingDirectory(this, tl("Choose your games folder"));
        if (folder.isEmpty() || !folders->findItems(QDir::toNativeSeparators(folder), Qt::MatchExactly).isEmpty()) return;
        folders->addItem(QDir::toNativeSeparators(folder));
        save();
    });
    connect(removeButton, &QPushButton::clicked, this, [folders, save] {
        delete folders->takeItem(folders->currentRow());
        save();
    });
    games->buttons({addButton, removeButton});
    games->note(tl("Games in %1, and in folders inside these, are found too. Those in a folder named after their system (\"PSX\", \"Dreamcast\", \"FBNeo\"...) are always recognized.").arg(native(data.roms())) + ' ' +
                tl("Removing a folder here doesn't delete any file, and favorites and play time are kept."));

    auto* artwork = new Card(tl("Artwork"));
    std::vector<std::pair<QVariant, QString>> kinds;
    for (const auto& kind : artworks()) kinds.emplace_back(kind.id, tl(kind.name));
    artwork->row(tl("Artwork type"), choice(kinds, settings.artwork(), [this](const QVariant& id) { settings.setArtwork(id.toString()); emit coversChanged(); }));
    artwork->add(check(tl("Download it as games are shown"), settings.downloadCovers(), [this](bool on) { settings.setDownloadCovers(on); emit coversChanged(); }));
    artwork->note(tl("Each system can have artwork of its own, in Filter and artwork."));
    auto* downloads = new Card(tl("Downloads"));
    auto* covers = plainButton(tl("Download all artwork"));
    connect(covers, &QPushButton::clicked, this, &SettingsDialog::downloadAllCovers);
    auto* cheats = plainButton(tl("Download all cheats"));
    connect(cheats, &QPushButton::clicked, this, &SettingsDialog::downloadAllCheats);
    auto* others = new Card(tl("From other emulators"));
    auto* retroArch = plainButton(tl("Import RetroArch artwork..."));
    connect(retroArch, &QPushButton::clicked, this, &SettingsDialog::importCovers);
    downloads->buttons({covers, cheats});
    auto* saves = plainButton(tl("Import saves"));
    auto* from = new QMenu(saves);
    from->addAction(tl("Saves from a &folder..."), this, [this] { emit chooseSaves(false); });
    from->addAction(tl("Saves from a &ZIP file..."), this, [this] { emit chooseSaves(true); });
    saves->setMenu(from);
    others->buttons({saves, retroArch});
    auto* page = new QWidget;
    auto* layout = pageLayout(page);
    for (auto* card : {games, downloads, artwork, others}) layout->addWidget(card);
    layout->addStretch();
    return scrolling(page);
}

/** A slider from 0 to 100 in tens, with its number. */
QWidget* SettingsDialog::percentage(int value, const std::function<void(int)>& change) {
    auto* slider = new QSlider(Qt::Horizontal);
    constexpr int STEP = 10;
    slider->setRange(0, 100 / STEP);
    slider->setPageStep(1);
    slider->setValue(qRound(double(value) / STEP));
    auto* number = new QLabel(QString::number(value) + " %");
    number->setMinimumWidth(number->fontMetrics().horizontalAdvance("100 %"));
    connect(slider, &QSlider::valueChanged, this, [this, number, change](int step) {
        const int chosen = step * STEP;
        number->setText(QString::number(chosen) + " %");
        change(chosen);
        emit playChanged();
    });
    auto* widget = new QWidget;
    auto* row = new QHBoxLayout(widget);
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(slider, 1);
    row->addWidget(number);
    return widget;
}

/** One of [names], by its number. */
QWidget* SettingsDialog::steps(const QStringList& names, int value, const std::function<void(int)>& change) {
    auto* slider = new QSlider(Qt::Horizontal);
    slider->setRange(0, int(names.size()) - 1);
    slider->setPageStep(1);
    slider->setValue(value);
    auto* name = new QLabel(names[value]);
    int wide = 0;
    for (const auto& each : names) wide = std::max(wide, name->fontMetrics().horizontalAdvance(each));
    name->setMinimumWidth(wide);
    connect(slider, &QSlider::valueChanged, this, [this, name, names, change](int chosen) {
        name->setText(names[chosen]);
        change(chosen);
        emit playChanged();
    });
    auto* widget = new QWidget;
    auto* row = new QHBoxLayout(widget);
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(slider, 1);
    row->addWidget(name);
    return widget;
}

/** A list of choices: what's stored and its name. */
QComboBox* SettingsDialog::choice(const std::vector<std::pair<QVariant, QString>>& all, const QVariant& now, const std::function<void(const QVariant&)>& change) {
    auto* box = new ChoiceBox;
    for (const auto& [value, name] : all) box->addItem(name, value);
    box->setCurrentIndex(std::max(0, box->findData(now)));
    connect(box, &QComboBox::activated, this, [this, box, change] {
        change(box->currentData());
        emit playChanged();
    });
    return box;
}

QCheckBox* SettingsDialog::check(const QString& name, bool on, const std::function<void(bool)>& change) {
    auto* box = new QCheckBox(name);
    box->setChecked(on);
    connect(box, &QCheckBox::toggled, this, [this, change](bool now) {
        change(now);
        emit playChanged();
    });
    return box;
}

/** A round sample of a colour. */
static QIcon dot(const QColor& color) {
    QPixmap picture(64, 64);
    picture.fill(Qt::transparent);
    QPainter painter(&picture);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawEllipse(6, 6, 52, 52);
    return picture;
}

QWidget* SettingsDialog::generalPage() {
    auto* look = new Card(tl("Appearance"));
    auto* tint = check(tl("Background tint"), settings.backgroundTint(), [this](bool on) {
        settings.setBackgroundTint(on);
        emit themeChanged();
    });
    tint->setEnabled(settings.theme() != "black");
    look->row(tl("Theme"), choice({{"system", tl("Follow system")}, {"light", text("theme_light")}, {"dark", tl("Dark")}, {"black", tl("OLED Black")}}, settings.theme(), [this, tint](const QVariant& theme) {
        settings.setTheme(theme.toString());
        tint->setEnabled(settings.theme() != "black");
        emit themeChanged();
    }));
    std::vector<std::pair<QVariant, QString>> names;
    std::vector<QColor> samples;
    if (systemHasAccent()) {
        names.emplace_back("system", tl("Follow system"));
        samples.emplace_back();
    }
    for (const auto& [id, name, sample] : accentColors()) {
        names.emplace_back(id, name);
        samples.push_back(sample);
    }
    auto* color = choice(names, accentInUse(settings.accentColor()), [this](const QVariant& id) {
        settings.setAccentColor(id.toString());
        emit themeChanged();
    });
    for (int i = 0; i < color->count(); i++) if (samples[size_t(i)].isValid()) color->setItemIcon(i, dot(samples[size_t(i)]));
    look->row(tl("Theme color"), color);
    look->add(tint);
    std::vector<std::pair<QVariant, QString>> all {{QString(), tl("Follow system")}};
    for (const auto& [id, name] : languages()) all.emplace_back(id, name);
    look->row(text("settings_title_language"), choice(all, settings.language(), [this](const QVariant& language) { settings.setLanguage(language.toString()); }));
    look->note(tl("The language changes the next time NeoBandit starts."));
    auto* start = new Card(tl("When the app starts"));
    std::vector<std::pair<QVariant, QString>> starts;
    for (int i = 0; i < int(bigScreenStarts().size()); i++) starts.emplace_back(i, bigScreenStarts()[i]);
    start->row(tl("Start in"), choice(starts, settings.startBigScreen(), [this](const QVariant& when) { settings.setStartBigScreen(when.toInt()); }));
    start->row(tl("Desktop UI start screen"), choice({{0, tl("All games")}, {1, tl("Favorites")}, {2, tl("Recent")}, {3, tl("Most played")}, {4, tl("Discover")}}, settings.startScreen(),
                                     [this](const QVariant& kind) { settings.setStartScreen(kind.toInt()); }));
    start->row(tl("Full screen UI start screen"), choice({{0, tl("Home")}, {1, tl("All games")}, {2, tl("Favorites")}, {3, tl("Systems")}}, settings.bigScreenTab(), [this](const QVariant& tab) { settings.setBigScreenTab(tab.toInt()); }));
    start->add(check(tl("Open last game on launch"), settings.openLastGame(), [this](bool on) { settings.setOpenLastGame(on); }));
    auto* screenshots = new QLineEdit(QDir::toNativeSeparators(settings.screenshots()));
    screenshots->setReadOnly(true);
    auto* open = new QPushButton(tl("Open"));
    auto* choose = new QPushButton(tl("Choose..."));
    auto* usual = new QPushButton(tl("Default"));
    for (auto* button : {open, choose, usual}) button->setAutoDefault(false);
    const auto setScreenshots = [this, screenshots](const QString& folder) {
        settings.setScreenshots(folder);
        screenshots->setText(QDir::toNativeSeparators(settings.screenshots()));
        emit playChanged();
    };
    connect(open, &QPushButton::clicked, this, [this] {
        // It isn't there before the first screenshot.
        QDir().mkpath(settings.screenshots());
        QDesktopServices::openUrl(QUrl::fromLocalFile(settings.screenshots()));
    });
    connect(choose, &QPushButton::clicked, this, [this, setScreenshots] {
        // The nearest one that is there.
        QDir from(settings.screenshots());
        while (!from.exists() && !from.isRoot()) from.setPath(QFileInfo(from.path()).path());
        const auto folder = QFileDialog::getExistingDirectory(this, tl("Choose the folder for screenshots"), from.path());
        if (!folder.isEmpty()) setScreenshots(folder);
    });
    connect(usual, &QPushButton::clicked, this, [setScreenshots] { setScreenshots({}); });
    auto* pictures = new Card(tl("Screenshots"));
    pictures->add(screenshots);
    pictures->buttons({open, choose, usual});
    auto* updates = new Card(tl("Updates"));
    updates->row(tl("Check for updates"), choice({{0, tl("Never")}, {1, tl("Daily")}, {7, tl("Weekly")}, {30, tl("Monthly")}}, settings.updateDays(),
                                             [this](const QVariant& days) { settings.setUpdateDays(days.toInt()); }));
    auto* now = plainButton(tl("Check for updates now"));
    connect(now, &QPushButton::clicked, this, &SettingsDialog::checkForUpdates);
    updates->buttons({now});
    auto* page = new QWidget;
    auto* layout = pageLayout(page);
    for (auto* card : {look, start, pictures, updates}) layout->addWidget(card);
    layout->addStretch();
    return scrolling(page);
}

QWidget* SettingsDialog::advancedPage() {
    auto* setup = plainButton(text("settings_title_first_launch_setup"));
    connect(setup, &QPushButton::clicked, this, [this] {
        // It changes what this window shows.
        close();
        emit runSetup();
    });
    auto* start = new Card;
    start->note(text("settings_description_first_launch_setup"));
    start->buttons({setup});
    auto* reset = plainButton(tl("Reset all settings..."));
    reset->setObjectName("danger");
    connect(reset, &QPushButton::clicked, this, [this] {
        if (!confirm(this, tl("Reset all settings"), tl("Set every setting back to its default, the controls and the systems' included?\n\n"
                "Your games folders, favorites, play time, saves and covers are kept."), tl("Reset"))) return;
        emit resetAll();
        // It still shows the old ones.
        close();
    });
    auto* resets = new Card;
    resets->add(warningBox(tl("Your controls and every system's settings are reset too.")));
    resets->buttons({reset});
    auto* page = new QWidget;
    auto* layout = pageLayout(page);
    for (auto* card : {start, resets}) layout->addWidget(card);
    // Not over a running game.
    start->setVisible(playing == nullptr);
    layout->addStretch();
    return scrolling(page);
}

QWidget* SettingsDialog::drivePage() {
    auto* account = new Card("Google Drive");
    auto* state = new QLabel;
    state->setWordWrap(true);
    account->add(state);
    auto* link = plainButton(tl("Link..."));
    auto* now = plainButton(tl("Sync now"));
    account->buttons({link, now});
    account->note(tl("Your saves, on every device linked to the same account: the Android app has them too. They are in a hidden folder "
                  "of NeoBandit's in your Drive, the only one it can see.") + ' ' +
                  tl("When a game was played on two devices without a sync between them, the newest save wins, and the other one stays next to it, ending in .backup1."));
    auto* always = new Card(tl("When"));
    always->add(check(text("settings_save_sync_enable_auto"), settings.autoSync(), [this](bool on) { settings.setAutoSync(on); }));
    always->note(tl("When the app starts, and before and after each game."));
    auto* states = new Card(text("settings_save_sync_include_states"));
    states->note(text("settings_save_sync_include_states_description") + ". " + tl("They only load where the core has the same version."));
    const auto choices = [this](bool heavy) {
        const auto offered = systemsWithStates(heavy);
        auto* table = new QWidget;
        auto* grid = new QGridLayout(table);
        grid->setContentsMargins(0, 0, 0, 0);
        std::vector<QCheckBox*> all;
        for (const auto& maker : systemsByMaker()) {
            for (const auto* system : maker.systems) {
                const auto id = QString::fromStdString(system->dbName);
                if (!offered.contains(id)) continue;
                auto* box = check(systemName(*system), settings.syncedStates().contains(id), [this, id](bool on) {
                    auto chosen = settings.syncedStates();
                    chosen.removeAll(id);
                    if (on) chosen << id;
                    settings.setSyncedStates(chosen);
                });
                grid->addWidget(box, int(all.size()) / 2, int(all.size()) % 2);
                all.push_back(box);
            }
        }
        return std::pair(table, all);
    };
    const auto [lightTable, light] = choices(false);
    auto* everyLight = plainButton({});
    const auto allLight = [light] { return std::ranges::all_of(light, &QCheckBox::isChecked); };
    const auto nameEveryLight = [everyLight, allLight] {
        everyLight->setText(text(allLight() ? "settings_save_sync_light_states_all_off" : "settings_save_sync_light_states_all_on"));
    };
    for (auto* box : light) connect(box, &QCheckBox::toggled, this, nameEveryLight);
    connect(everyLight, &QPushButton::clicked, this, [light, allLight] {
        const bool on = !allLight();
        for (auto* box : light) box->setChecked(on);
    });
    nameEveryLight();
    states->heading(text("settings_save_sync_light_states"));
    states->buttons({everyLight});
    states->add(lightTable);
    states->heading(text("settings_save_sync_heavy_states"));
    states->add(cautionBox(text("settings_save_sync_heavy_states_warning")));
    states->add(choices(true).first);

    const auto update = [this, state, link, now] {
        const auto last = drive.lastSync().isValid() ? tl("Last sync: %1").arg(QLocale().toString(drive.lastSync().toLocalTime(), QLocale::ShortFormat)) : tl("Not synced yet");
        state->setText(drive.linking() ? tl("Answer Google's question in your browser.") :
                       !drive.linked() ? tl("Not linked.") : (drive.account().isEmpty() ? tl("Linked") : tl("Linked to %1").arg(drive.account())) + ".\n" + (drive.syncing() ? tl("Syncing...") : last));
        link->setText(drive.linking() ? tl("Cancel") : drive.linked() ? tl("Unlink") : tl("Link..."));
        link->setEnabled(!drive.syncing());
        now->setEnabled(drive.linked() && !drive.syncing() && !drive.linking());
    };
    connect(link, &QPushButton::clicked, this, [this, update] {
        if (drive.linking()) drive.cancelLink();
        else if (!drive.linked()) emit linkDrive();
        else if (confirm(this, tl("Unlink"), tl("Stop syncing with Google Drive on this computer?\n\nNo save is deleted, here or there, and your other devices stay linked."), tl("Unlink"))) drive.unlink();
        update();
    });
    connect(now, &QPushButton::clicked, this, [this, update] { emit syncDrive(); update(); });
    connect(&drive, &Drive::changed, state, update);
    connect(&drive, &Drive::linkEnded, state, update);
    connect(&drive, &Drive::progress, state, [state](int done, int all) { state->setText(tl("Syncing: %1 of %2").arg(done).arg(all)); });
    connect(&drive, &Drive::finished, state, update);
    update();
    auto* page = new QWidget;
    auto* layout = pageLayout(page);
    for (auto* card : {account, always, states}) layout->addWidget(card);
    layout->addStretch();
    return scrolling(page);
}

QWidget* SettingsDialog::helpPage() {
    auto* help = new Card;
    std::vector<QPushButton*> buttons;
    const auto add = [&](const QString& name, const QString& description, const QString& button, auto does) {
        auto* made = buttons.emplace_back(plainButton(button));
        connect(made, &QPushButton::clicked, this, does);
        help->row(name, description, made);
    };
    const auto link = [&](const QString& name, const QString& description, const char* address) {
        add(name, description, tl("Open"), [address] { QDesktopServices::openUrl(QUrl(address)); });
    };
    link(text("about_report_bug"), text("about_report_bug_description"), PROBLEMS_PAGE);
    link("Wiki", text("about_wiki_description"), WIKI);
    link("GitHub", text("about_github_description"), PROJECT_PAGE);
    add(tl("Copy version info"), text("about_copy_version_description"), tl("Copy"), [this] {
        QGuiApplication::clipboard()->setText(versionReport(settings, gamepads, false));
        mention(tl("Copied"));
    });
    add(tl("Show the log"), text("about_log_description"), tl("Show"), [this] { showInFolder(QString::fromStdString(data.logFile())); });
    add(tl("Emulated systems"), text("about_systems_description"), tl("Show"), [this] { showSystems(this, data); });
    add(tl("Licenses"), LICENSE_KINDS, tl("Show"), [this] { showLicenses(this); });
    add(text("settings_title_about"), tl("Version %1").arg(APP_VERSION), tl("Show"), [this] { AboutDialog(this).exec(); });
    int wide = 110;
    for (const auto* each : buttons) wide = std::max(wide, each->sizeHint().width());
    for (auto* each : buttons) each->setFixedWidth(wide);
    auto* all = new QWidget;
    auto* layout = pageLayout(all);
    layout->addWidget(help);
    layout->addStretch();
    return scrolling(all);
}

QWidget* SettingsDialog::gamesPage() {
    auto* fast = new Card(tl("Fast-forward"));
    fast->row(tl("Fast-forward speed"), choice({{2, "x2"}, {4, "x4"}, {6, "x6"}, {8, "x8"}}, settings.fastForwardSpeed(),
                              [this](const QVariant& speed) { settings.setFastForwardSpeed(speed.toInt()); }));
    auto* lower = percentage(settings.fastForwardVolume(), [this](int volume) { settings.setFastForwardVolume(volume); });
    lower->setEnabled(settings.fastForwardSound() == "lower");
    fast->row(tl("Audio while fast-forwarding"), choice({{"normal", tl("Normal")}, {"mute", tl("Mute")}, {"lower", tl("Lower volume")}}, settings.fastForwardSound(),
                              [this, lower](const QVariant& sound) {
        settings.setFastForwardSound(sound.toString());
        lower->setEnabled(sound == "lower");
    }));
    fast->row(tl("Fast-forward volume"), lower);
    auto* saves = new Card(tl("Autosave"));
    saves->add(check(tl("Autosave on exit"), settings.autoSave(), [this](bool on) { settings.setAutoSave(on); }));
    saves->note(tl("Games continue from where you left them. Off, they start from the beginning; what you save inside the game is always kept."));
    saves->row(tl("Autosave while playing"), choice({{0, tl("Off")}, {5, tl("Every 5 minutes")}, {10, tl("Every 10 minutes")}, {15, tl("Every 15 minutes")},
                                                   {20, tl("Every 20 minutes")}, {25, tl("Every 25 minutes")}, {30, tl("Every 30 minutes")}}, settings.autoSaveMinutes(),
                                                  [this](const QVariant& minutes) { settings.setAutoSaveMinutes(minutes.toInt()); }));
    if (drive.available()) {
        auto* cloud = plainButton(text("settings_title_save_sync"));
        connect(cloud, &QPushButton::clicked, this, [this] { names->setCurrentRow(driveRow); });
        saves->row(text("settings_description_save_sync"), cloud);
    }
    auto* window = new Card(tl("Window"));
    window->add(check(tl("Start games in full screen"), settings.startFullscreen(), [this](bool on) { settings.setStartFullscreen(on); }));
    window->add(check(tl("Pause on focus loss"), settings.pauseInBackground(), [this](bool on) { settings.setPauseInBackground(on); }));
    auto* page = new QWidget;
    auto* layout = pageLayout(page);
    for (auto* card : {window, saves, fast}) layout->addWidget(card);
    layout->addStretch();
    return scrolling(page);
}

/** One card, as a page. */
static QWidget* pageOf(Card* card) {
    auto* page = new QWidget;
    auto* layout = pageLayout(page);
    layout->addWidget(card);
    layout->addStretch();
    return page;
}

QWidget* SettingsDialog::rumblePage() {
    auto* strength = percentage(settings.rumbleStrength(), [this](int value) { settings.setRumbleStrength(value); });
    strength->setEnabled(settings.rumble());
    auto* rumble = new Card(tl("Rumble"));
    rumble->add(check(tl("Rumble"), settings.rumble(), [this, strength](bool on) {
        settings.setRumble(on);
        strength->setEnabled(on);
    }));
    rumble->row(tl("Rumble strength"), strength);
    return pageOf(rumble);
}

QWidget* SettingsDialog::touchPage() {
    auto* touch = new Card(tl("Touch controls"));
    auto* fastButton = check(text("settings_title_fast_forward_button"), settings.touchFastForward(), [this](bool on) { settings.setTouchFastForward(on); });
    auto* turboButton = check(text("settings_title_turbo_button"), settings.touchTurbo(), [this](bool on) { settings.setTouchTurbo(on); });
    const auto show = [fastButton, turboButton](bool on) { for (auto* each : {fastButton, turboButton}) each->setEnabled(on); };
    touch->add(check(tl("Show them when the screen is touched"), settings.touchControls(), [this, show](bool on) {
        settings.setTouchControls(on);
        show(on);
    }));
    show(settings.touchControls());
    touch->add(fastButton);
    touch->add(turboButton);
    touch->note(tl("They hide when a key or a gamepad is used. Their size and place are in the game's menu, Edit touch controls."));
    return pageOf(touch);
}

/** The names come later: asking the drivers may take a moment. */
QComboBox* SettingsDialog::graphicsCardChoice() {
    const auto chosen = settings.graphicsCard();
    std::vector<std::pair<QVariant, QString>> all {{QString(), tl("Automatic")}};
    if (!chosen.isEmpty()) all.emplace_back(chosen, chosen);
    auto* box = choice(all, chosen, [this](const QVariant& name) { settings.setGraphicsCard(name.toString()); });
    box->setEnabled(settings.graphicsApi() != GraphicsApi::OpenGL);
    QThreadPool::globalInstance()->start([box = QPointer(box)] {
        QStringList names;
        for (const auto& name : graphicsCards()) names << QString::fromStdString(name);
        QMetaObject::invokeMethod(qApp, [box, names] {
            if (box == nullptr) return;
            for (const auto& name : names) if (box->findData(name) < 0) box->addItem(name, name);
            // Its page: it is in a card of it.
            Card::evenOut(*box->parentWidget()->parentWidget());
        });
    });
    return box;
}

QWidget* SettingsDialog::videoPage() {
    auto* picture = new Card(tl("Picture"));
    std::vector<std::pair<QVariant, QString>> filters;
    for (const auto& [id, name] : videoFilters()) filters.emplace_back(id, name);
    auto* quality = steps(hdQualities(), settings.hdQuality(), [this](int chosen) { settings.setHdQuality(chosen); });
    quality->setEnabled(settings.usesHd());
    // The systems' own filters are in another page.
    connect(this, &SettingsDialog::playChanged, quality, [this, quality] { quality->setEnabled(settings.usesHd()); });
    auto* filter = choice(filters, settings.filter(), [this](const QVariant& id) { settings.setFilter(id.toString()); });
    picture->row(tl("Video filter"), filter);
    picture->row(tl("HD mode quality"), quality);
    picture->add(cautionBox(text("video_filter_warning")));
    picture->note(tl("Each system can have a filter of its own, in Filter and artwork."));
    picture->row(text("setting_ppsspp_internal_resolution"), choice(resolutions(), settings.resolution(), [this](const QVariant& resolution) {
        settings.setResolution(resolution.toString());
        emit resolutionChanged();
    }));
    picture->add(warningBox(text("setting_description_internal_resolution")));
    picture->add(cautionBox(text(REOPEN)));
    picture->note(text("setting_note_internal_resolution"));
    picture->add(check(text("settings_title_immersive_mode"), settings.immersive(), [this](bool on) { settings.setImmersive(on); }));
    picture->note(text("settings_description_immersive_mode") + ".");
    auto* graphics = new Card(tl("Graphics"));
    auto* card = graphicsCardChoice();
    graphics->row(tl("Graphics API"), choice(graphicsApis(), int(settings.graphicsApi()), [this, card](const QVariant& api) {
        settings.setGraphicsApi(GraphicsApi(api.toInt()));
        card->setEnabled(settings.graphicsApi() != GraphicsApi::OpenGL);
    }));
    graphics->row(tl("Graphics card"), card);
    graphics->add(cautionBox(text(REOPEN)));
    graphics->note(tl("On battery, Automatic uses the integrated card: it saves power, but heavy games may run slower."));
    graphics->note(tl(NATIVE_NOTE));
    std::vector<std::pair<QVariant, QString>> limits;
    for (const int fps : maxFpsChoices()) limits.emplace_back(fps, maxFpsName(fps));
    auto* rate = new Card(tl("Frame rate"));
    std::vector<std::pair<QVariant, QString>> modes;
    for (int i = 0; i < int(fpsModes().size()); i++) modes.emplace_back(i, fpsModes()[i]);
    rate->row(tl("Show FPS"), choice(modes, settings.fpsMode(), [this](const QVariant& mode) { settings.setFpsMode(mode.toInt()); }));
    rate->row(tl("Position"), choice({{false, tl("Top left")}, {true, tl("Top right")}}, settings.fpsOnRight(),
                                         [this](const QVariant& right) { settings.setFpsOnRight(right.toBool()); }));
    rate->row(tl("Max FPS"), choice(limits, settings.maxFps(), [this](const QVariant& fps) { settings.setMaxFps(fps.toInt()); }));
    rate->note(tl("30 is lighter and saves battery. Games of these consoles don't go over 60 (a few reach 75), and fast-forward shows 60 at most. "
                  "The game's speed never changes."));
    rate->note(tl(UNCAPPED_NOTE));
    auto* sound = new Card(tl("Sound"));
    sound->row(tl("Volume"), percentage(settings.volume(), [this](int volume) { settings.setVolume(volume); }));
    std::vector<std::pair<QVariant, QString>> inputs {{QString::fromStdString(DEFAULT_MICROPHONE), tl("Follow system")}, {QString::fromStdString(NO_MICROPHONE), tl("Off")}};
    for (const auto& name : microphones()) inputs.emplace_back(QString::fromStdString(name), QString::fromStdString(name));
    const auto chosen = settings.microphone();
    if (std::none_of(inputs.begin(), inputs.end(), [&](const auto& input) { return input.first == chosen; })) inputs.emplace_back(chosen, tl("%1 (not connected)").arg(chosen));
    const auto key = settings.keyboard().of(Action::L2);
    sound->row(tl("Microphone"), choice(inputs, chosen, [this](const QVariant& name) { settings.setMicrophone(name.toString()); }));
    sound->note(tl("For Nintendo DS games. They only hear it while you hold L2.") + ' ' + (key.empty() ? QString() : tl("On the keyboard: %1.").arg(QString::fromStdString(keyName(key.front()))) + ' ') +
                          tl("In Core settings it can stay on, or be a pretend one that blows."));
    auto* page = new QWidget;
    auto* layout = pageLayout(page);
    for (auto* card : {picture, rate, graphics, sound}) layout->addWidget(card);
    layout->addStretch();
    return scrolling(page);
}

QWidget* SettingsDialog::bySystemPage() {
    std::vector<ChoiceBox*> filters, kinds;
    QStringList systems;
    const auto box = [&](std::vector<ChoiceBox*>& all, const std::vector<std::pair<QString, QString>>& choices, const QString& now, QGridLayout* grid, int line, const std::function<void(const QString&)>& change) {
        auto* widget = new ChoiceBox(grid->parentWidget());
        widget->addItem(tl("Default"), QString());
        for (const auto& [id, shown] : choices) widget->addItem(shown, id);
        widget->setCurrentIndex(std::max(0, widget->findData(now)));
        connect(widget, &QComboBox::activated, this, [widget, change] { change(widget->currentData().toString()); });
        grid->addWidget(widget, line, &all == &filters ? 2 : 3);
        all.push_back(widget);
    };
    std::vector<std::pair<QString, QString>> artwork;
    for (const auto& kind : artworks()) artwork.emplace_back(kind.id, tl(kind.name));
    auto* page = new QWidget(pages);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* warning = cautionBox(text("video_filter_warning"));
    // As wide as the cards, without their margin.
    warning->setMaximumWidth(PAGE_WIDTH - 6);
    layout->addWidget(warning);
    layout->addWidget(noteLabel(tl("Default is the filter in Video and sound, and the artwork in Library.")));
    auto* content = new QWidget;
    auto* inside = pageLayout(content);
    layout->addWidget(scrolling(content), 1);
    for (const auto& maker : systemsByMaker()) {
        auto* card = new Card(tl(maker.name));
        inside->addWidget(card);
        auto* table = new QWidget;
        auto* grid = new QGridLayout(table);
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setVerticalSpacing(5);
        grid->setColumnStretch(1, 1);
        grid->addWidget(noteLabel(tl("Video filter")), 0, 2);
        grid->addWidget(noteLabel(tl("Artwork")), 0, 3);
        card->add(table);
        int line = 1;
        for (const auto* system : maker.systems) {
            auto* picture = new QLabel;
            picture->setPixmap(QIcon(":/systems/" + systemGroup(*system) + ".png").pixmap(QSize(20, 20), devicePixelRatioF()));
            grid->addWidget(picture, line, 0);
            grid->addWidget(new QLabel(systemName(*system)), line, 1);
            const auto dbName = QString::fromStdString(system->dbName);
            box(filters, videoFilters(), settings.systemFilter(dbName), grid, line, [this, dbName](const QString& id) {
                settings.setSystemFilter(dbName, id);
                emit playChanged();
            });
            systems << dbName;
            box(kinds, artwork, settings.systemArtwork(dbName), grid, line, [this, dbName](const QString& id) {
                settings.setSystemArtwork(dbName, id);
                emit coversChanged();
            });
            line++;
        }
    }
    auto* resetFilters = plainButton(tl("Reset all video filters..."));
    connect(resetFilters, &QPushButton::clicked, this, [this, filters] {
        if (!confirm(this, tl("Reset all video filters"), tl("Set the video filter of every system back to Default?"), tl("Reset"))) return;
        settings.clearSystemFilters();
        for (auto* each : filters) each->setCurrentIndex(0);
        emit playChanged();
    });
    auto* resetArtwork = plainButton(tl("Reset all artwork types..."));
    connect(resetArtwork, &QPushButton::clicked, this, [this, kinds, systems] {
        if (!confirm(this, tl("Reset all artwork types"), tl("Set the artwork type of every system back to Default?"), tl("Reset"))) return;
        settings.clearSystemArtworks();
        for (size_t i = 0; i < kinds.size(); i++) kinds[i]->setCurrentIndex(std::max(0, kinds[i]->findData(settings.systemArtwork(systems[i]))));
        emit coversChanged();
    });
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(resetFilters);
    buttons->addWidget(resetArtwork);
    buttons->addStretch();
    layout->addLayout(buttons);
    return page;
}

QWidget* SettingsDialog::coresPage() {
    auto* page = new QWidget(pages);
    auto* outside = new QVBoxLayout(page);
    outside->setContentsMargins(0, 0, 0, 0);
    auto* layout = new QHBoxLayout;
    layout->setSpacing(12);
    outside->addLayout(layout, 1);
    auto* list = new QListWidget;
    list->setFixedWidth(210);
    list->setObjectName("sidebar");
    list->setFrameShape(QFrame::NoFrame);
    list->ensurePolished();
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    layout->addWidget(list);
    layout->addWidget(scroll, 1);
    // By row; none for the makers' names.
    std::vector<const catalog::GameSystem*> systems;
    for (const auto& maker : systemsByMaker()) {
        auto* title = new QListWidgetItem(tl(maker.name), list);
        title->setFlags(Qt::NoItemFlags);
        systems.push_back(nullptr);
        for (const auto* system : maker.systems) {
            systems.push_back(system);
            list->addItem(new QListWidgetItem(QIcon(":/systems/" + systemGroup(*system) + ".png"), systemName(*system)));
        }
    }
    const auto show = [this, scroll, systems](int row) {
        auto* content = new QWidget;
        auto* contentLayout = pageLayout(content);
        scroll->setWidget(content);
        if (row >= 0 && systems[size_t(row)] != nullptr) showSystem(*systems[size_t(row)], contentLayout);
        contentLayout->addStretch();
        Card::evenOut(*content);
    };
    connect(list, &QListWidget::currentRowChanged, this, show);
    const auto now = std::ranges::find(systems, playing);
    list->setCurrentRow(playing != nullptr && now != systems.end() ? int(now - systems.begin()) : 1);
    auto* one = plainButton(tl("Reset this system..."));
    connect(one, &QPushButton::clicked, this, [this, systems, list, show] {
        const int row = list->currentRow();
        const auto* system = row >= 0 ? systems[size_t(row)] : nullptr;
        if (system == nullptr || !confirm(this, tl("Reset this system"), tl("Set the core settings of %1 back to their defaults?").arg(systemName(*system)), tl("Reset"))) return;
        resetSystem(*system);
        show(row);
    });
    auto* all = plainButton(tl("Reset every system..."));
    connect(all, &QPushButton::clicked, this, [this, systems, list, show] {
        if (!confirm(this, tl("Reset every system"), tl("Set the core settings of every system back to their defaults?"), tl("Reset"))) return;
        for (const auto* system : systems) if (system != nullptr) resetSystem(*system);
        show(list->currentRow());
    });
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(one);
    buttons->addWidget(all);
    buttons->addStretch();
    outside->addLayout(buttons);
    return page;
}

void SettingsDialog::resetSystem(const catalog::GameSystem& system) {
    const auto coreId = QString::fromStdString(system.cores.front().coreId);
    if (coreId == "MELONDS") settings.setDsUsername({});
    for (const auto& each : coreSettings(system)) {
        if (settings.coreChoice(each.key).isEmpty()) continue;
        settings.clearCoreChoice(each.key);
        emit coreOptionChanged(coreId, QString::fromStdString(each.setting.key), QString::fromStdString(each.inCore(settings, each.initial)));
    }
    for (const auto& each : controllerSettings(system)) {
        each.choose(settings, each.kinds.front().first);
        emit controllerChanged(each.key, each.kinds.front().first);
    }
}

void SettingsDialog::showSystem(const catalog::GameSystem& system, QVBoxLayout* page) {
    const auto& config = system.cores.front();
    const auto* core = catalog::findCore(config.coreId);
    if (core == nullptr) return;
    const auto coreId = QString::fromStdString(core->id);
    auto* card = new Card(systemName(system));
    page->addWidget(card);

    const auto all = coreSettings(system);
    if (!hasCoreSettings(system)) card->note(tl("It has none."));
    int section = all.empty() ? 0 : all.front().setting.section;

    for (const auto& each : all) {
        const auto& setting = each.setting;
        const auto& values = each.values;
        const auto current = each.chosen(settings);
        auto store = [this, each, coreId](const QString& value) {
            each.choose(settings, value.toStdString());
            emit coreOptionChanged(coreId, QString::fromStdString(each.setting.key), QString::fromStdString(each.inCore(settings, value.toStdString())));
        };

        if (setting.section != section) {
            section = setting.section;
            card = new Card;
            page->addWidget(card);
        }
        const auto name = each.name();
        if (each.isSwitch()) {
            // A single "&" would underline the next letter.
            auto* box = new QCheckBox(QString(name).replace('&', "&&"));
            box->setChecked(current == "enabled");
            connect(box, &QCheckBox::toggled, this, [store](bool on) { store(on ? "enabled" : "disabled"); });
            card->add(box);
            if (const auto cache = lemuroid::saves::shaderCache(core->id); cache && cache->option == setting.key) addShaderCache(core->id, box, card);
        } else {
            auto* choice = new ChoiceBox;
            for (const auto& value : values) choice->addItem(each.nameOf(value), QString::fromStdString(value));
            choice->setCurrentIndex(coreoptions::currentIndex(values, current));
            connect(choice, &QComboBox::activated, this, [choice, store] { store(choice->currentData().toString()); });
            card->row(QString(name).replace('&', "&&"), choice);
        }
        if (setting.description) if (const auto more = text(*setting.description); !more.isEmpty()) card->add(isDemanding(setting) ? warningBox(more) : cautionBox(more));
        if (setting.needsRestart) card->add(cautionBox(text(REOPEN)));
    }
    if (core->id == "MELONDS") {
        auto* name = new QLineEdit(settings.dsUsername());
        name->setPlaceholderText(text("core_settings_ds_username_none"));
        name->setMaxLength(10);
        connect(name, &QLineEdit::textEdited, this, [this](const QString& now) {
            settings.setDsUsername(QString::fromStdString(coreoptions::dsUsername(now.toStdString())));
        });
        card = new Card;
        card->row(text("core_settings_ds_username"), name);
        card->note(text("core_settings_ds_username_description"));
        card->add(cautionBox(text(REOPEN)));
        page->addWidget(card);
    }
    if (const auto controllers = controllerSettings(system); !controllers.empty()) {
        // The console's name is on the first card.
        if (!all.empty()) page->addWidget(card = new Card(text("core_settings_category_controllers")));
        for (const auto& each : controllers) {
            std::vector<std::pair<QVariant, QString>> kinds;
            for (const auto& [id, name] : each.kinds) kinds.emplace_back(id, name);
            card->row(each.name, choice(kinds, each.chosen(settings), [this, each](const QVariant& kind) {
                each.choose(settings, kind.toString());
                emit controllerChanged(each.key, kind.toString());
            }));
        }
    }
}

/** What the cache takes, with a button to delete it. Turning it off deletes it too. */
void SettingsDialog::addShaderCache(const std::string& coreId, QCheckBox* on, Card* card) {
    const auto folder = QString::fromStdString(data.shaderCache(coreId));
    auto* button = plainButton({});
    const bool busy = playing != nullptr && playing->cores.front().coreId == coreId;
    const auto refresh = [button, folder, busy] {
        qint64 size = 0;
        QDirIterator files(folder, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (files.hasNext()) size += files.nextFileInfo().size();
        button->setText(size > 0 ? tl("Delete the shader cache (%1)").arg(QLocale().formattedDataSize(size, 1, QLocale::DataSizeTraditionalFormat)) : tl("The shader cache is empty"));
        button->setEnabled(size > 0 && !busy);
    };
    const auto clear = [this, folder, busy, refresh] {
        // A game has it open: it goes when the next one starts.
        if (busy) return;
        if (QDir(folder).exists() && !QDir(folder).removeRecursively()) warn(this, tl("The shader cache couldn't be deleted:") + '\n' + QDir::toNativeSeparators(folder));
        refresh();
    };
    connect(button, &QPushButton::clicked, this, clear);
    connect(on, &QCheckBox::toggled, this, [clear](bool checked) { if (!checked) clear(); });
    refresh();
    card->buttons({button});
    if (busy) card->note(tl("Close the game to delete it."));
}

QWidget* SettingsDialog::biosPage() {
    auto* page = new QWidget;
    auto* card = new Card("BIOS");
    pageLayout(page)->addWidget(card);
    card->note(tl("Put them in %1 or in any of your games folders, then press Refresh. Only some systems need them.").arg(native(data.bios())));
    biosTree = new QTreeWidget;
    biosTree->setHeaderLabels({tl("File"), tl("For"), tl("Description"), ""});
    biosTree->setRootIsDecorated(false);
    biosTree->setObjectName("files");
    biosTree->setFrameShape(QFrame::NoFrame);
    biosTree->setSelectionMode(QAbstractItemView::NoSelection);
    // By a column after a click on its name; until then, and each time the window opens, as they come.
    biosTree->header()->setSortIndicator(-1, Qt::AscendingOrder);
    biosTree->setSortingEnabled(true);
    // Each as wide as what it has, and the descriptions take the rest.
    biosTree->header()->setStretchLastSection(false);
    for (const int column : {0, 1}) biosTree->header()->setSectionResizeMode(column, QHeaderView::ResizeToContents);
    biosTree->header()->setSectionResizeMode(2, QHeaderView::Stretch);
    // Checks aren't counted: always as wide as the longest text, with the space that theme.cpp gives it.
    int widest = 0;
    using enum BiosFile::State;
    for (const auto state : {Found, Required, Recommended, Optional}) widest = std::max(widest, biosTree->fontMetrics().horizontalAdvance(BiosFile {{}, {}, {}, state}.stateName()));
    biosTree->header()->setSectionResizeMode(3, QHeaderView::Fixed);
    biosTree->header()->resizeSection(3, widest + 40);
    card->add(biosTree);
    auto* open = new QPushButton(tl("Open the BIOS folder"));
    connect(open, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdString(data.bios()))); });
    biosRefresh = new QPushButton(tl("Refresh"));
    // Looking for games also puts the BIOS files it finds in their place; updateBios() comes after.
    connect(biosRefresh, &QPushButton::clicked, this, [this] {
        biosRefresh->setEnabled(false);
        emit lookForGames();
    });
    auto* check = new QPushButton(text("bios_check_title"));
    connect(check, &QPushButton::clicked, this, &SettingsDialog::checkBios);
    card->buttons({check, open, biosRefresh});
    updateBios();
    return scrolling(page);
}

void SettingsDialog::changeEvent(QEvent* event) {
    QDialog::changeEvent(event);
    if (event->type() == QEvent::PaletteChange && biosTree != nullptr) {
        // It may still be looking for them.
        const bool ready = biosRefresh->isEnabled();
        updateBios();
        biosRefresh->setEnabled(ready);
    }
}

void SettingsDialog::updateBios() {
    if (biosTree == nullptr) return;
    biosRefresh->setEnabled(true);
    const int scrolled = biosTree->verticalScrollBar()->value();
    biosTree->clear();
    // Sorted once, with all of them and their states.
    biosTree->setSortingEnabled(false);
    const QIcon check(palette().color(QPalette::Window).lightness() < 128 ? ":/icons/found-dark.png" : ":/icons/found-light.png");
    const auto found = check.pixmap(QSize(16, 16), devicePixelRatioF());
    for (const auto& file : biosFiles(data)) {
        auto* item = new BiosItem(biosTree, {file.name, file.system, file.description, file.stateName()});
        item->state = file.state;
        if (file.state == BiosFile::State::Found) {
            item->setText(3, {});
            item->setData(3, Qt::AccessibleTextRole, file.stateName());
            // An item's own icon can't be centered.
            auto* label = new QLabel;
            label->setPixmap(found);
            label->setAlignment(Qt::AlignCenter);
            label->setToolTip(file.stateName());
            biosTree->setItemWidget(item, 3, label);
        } else if (file.state == BiosFile::State::Required) item->setForeground(3, QColor::fromRgb(warningColors().icon));
        else item->setForeground(3, palette().color(QPalette::PlaceholderText));
    }
    biosTree->setSortingEnabled(true);
    biosTree->verticalScrollBar()->setValue(scrolled);
}

} // namespace app
