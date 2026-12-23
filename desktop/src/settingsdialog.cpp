// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "settingsdialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QLocale>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QScreen>
#include <QStackedWidget>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <array>

#include "bios/bios.h"
#include "coreoptions/coreoptions.h"
#include "saves/saves.h"
#include "card.h"
#include "covers.h"
#include "keys.h"
#include "messages.h"
#include "microphone.h"
#include "texts.h"
#include "theme.h"

namespace catalog = lemuroid::catalog;
namespace coreoptions = lemuroid::coreoptions;

namespace app {

const std::vector<std::pair<QString, QString>>& videoFilters() {
    static const std::vector<std::pair<QString, QString>> filters = {
        {"auto", "Auto"}, {"hd", "HD mode"}, {"crt", "CRT"}, {"lcd", "LCD"}, {"smooth", "Smooth"}, {"sharp", "Sharp"}, {"scale2x", "Scale2x"},
    };
    return filters;
}

const QStringList& hdQualities() {
    static const QStringList names = {"Low", "Medium", "High"};
    return names;
}

static const std::vector<int>& maxFpsChoices() {
    // The usual screens' rates. Fast-forward is at most x8: 480 pictures a second in most games.
    static const std::vector<int> all = {0, 30, 60, 75, 90, 120, 144, 165, 180, 200, 240, 300, 360, 480};
    return all;
}

/** 0: automatic. */
static QString maxFpsName(int fps) { return fps == 0 ? QString("Automatic") : QString::number(fps); }

const QStringList& fpsModes() {
    static const QStringList names = {"Off", "FPS and speed", "Detailed"};
    return names;
}

namespace {

QString native(const std::string& path) { return QDir::toNativeSeparators(QString::fromStdString(path)); }

/** A drop-down list in a scrolling page: the wheel scrolls the page, instead of changing the choice. */
class ChoiceBox : public QComboBox {
public:
    ChoiceBox() {
        setFocusPolicy(Qt::StrongFocus);
        // A long choice, such as a microphone's name, is shortened.
        setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        setMinimumContentsLength(9);
    }

protected:
    void wheelEvent(QWheelEvent* event) override { event->ignore(); }
};

const std::string& snapshot() {
    static const std::string json = [] {
        QFile file(":/data/core_options_snapshot.json");
        return file.open(QIODevice::ReadOnly) ? file.readAll().toStdString() : std::string();
    }();
    return json;
}

/** A core's setting that can be changed. */
struct CoreSetting {
    catalog::ExposedSetting setting;
    std::vector<std::string> values;
    /** Without the user's choice. */
    std::string initial;
    /** The user's choice is kept under it. */
    QString key;
};

std::vector<CoreSetting> coreSettings(const catalog::GameSystem& system) {
    std::vector<CoreSetting> result;
    const auto& config = system.cores.front();
    const auto* core = catalog::findCore(config.coreId);
    if (core == nullptr) return result;
    const auto known = coreoptions::snapshotOptions(core->id, snapshot());
    const auto defaults = coreoptions::lemuroidDefaults(core->id, system.id);
    std::vector<catalog::ExposedSetting> all = config.exposedSettings;
    all.insert(all.end(), config.exposedAdvancedSettings.begin(), config.exposedAdvancedSettings.end());
    for (const auto& setting : all) {
        std::vector<std::string> coreValues;
        std::optional<std::string> coreDefault, ownDefault;
        for (const auto& option : known) {
            if (option.key != setting.key) continue;
            coreValues = option.values;
            coreDefault = option.coreDefault;
        }
        for (const auto& value : defaults) if (value.key == setting.key) ownDefault = value.value;
        // Not known without running the core: its own values.
        if (coreValues.empty()) for (const auto& value : setting.values) coreValues.push_back(value.key);
        auto values = coreoptions::entryValues(setting, coreValues);
        // Follows how a phone is held; here the core's normal layout is it.
        std::erase(values, std::string(coreoptions::SCREENS_LAYOUT_AUTO));
        if (values.empty()) continue;
        auto initial = coreoptions::defaultValue(values, ownDefault, coreDefault, values.front());
        result.push_back({setting, std::move(values), std::move(initial), QString::fromStdString(coreoptions::preferenceKey(setting.key, core->coreName))});
    }
    return result;
}

/** From one card to the next. */
QVBoxLayout* pageLayout(QWidget* page) {
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 6, 0);
    layout->setSpacing(12);
    return layout;
}

/** A button that isn't what Enter does. */
QPushButton* plainButton(const QString& name) {
    auto* button = new QPushButton(name);
    button->setAutoDefault(false);
    return button;
}

} // namespace

SettingsDialog::SettingsDialog(Settings& settings, const DataFolder& data, const std::vector<Controls::Gamepad>& gamepads,
                               const catalog::GameSystem* playing, QWidget* parent)
        : QDialog(parent), settings(settings), data(data), controlsPage(new ControlsPage(settings, gamepads, playing)), playing(playing) {
    setWindowTitle("Settings");
    // The controls need the most, and all of it fits on a 720p screen.
    const auto room = parentWidget()->screen()->availableSize();
    resize(std::min(1160, room.width() - 40), std::min(620, room.height() - 50));
    auto* pages = new QStackedWidget;
    names = new QListWidget;
    names->setFixedWidth(150);
    names->setObjectName("sidebar");
    names->setFrameShape(QFrame::NoFrame);
    // Its rows are measured before it's shown, and the style makes them taller.
    names->ensurePolished();
    auto add = [&](const QString& name, QWidget* page) {
        names->addItem(name);
        pages->addWidget(page);
    };
    add("General", generalPage());
    add("Library", libraryPage());
    add("Video and sound", videoPage());
    add("Games", gamesPage());
    add("Filter and artwork", bySystemPage());
    add("Core settings", coresPage());
    add("BIOS files", biosPage());
    // Last: see showControls().
    add("Controls", controlsPage);
    connect(names, &QListWidget::currentRowChanged, pages, &QStackedWidget::setCurrentIndex);
    names->setCurrentRow(0);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    // Enter on a button of the controls would close the window.
    buttons->button(QDialogButtonBox::Close)->setAutoDefault(false);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
    auto* middle = new QHBoxLayout;
    middle->addWidget(names);
    middle->addWidget(pages, 1);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(middle, 1);
    layout->addWidget(buttons);
}

void SettingsDialog::showControls() { names->setCurrentRow(names->count() - 1); }

QWidget* SettingsDialog::libraryPage() {
    auto* games = new Card("Games folders");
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
    auto* addButton = new QPushButton("Add folder...");
    auto* removeButton = new QPushButton("Remove");
    removeButton->setEnabled(false);
    connect(folders, &QListWidget::currentRowChanged, removeButton, [removeButton](int row) { removeButton->setEnabled(row >= 0); });
    connect(addButton, &QPushButton::clicked, this, [this, folders, save] {
        const auto folder = QFileDialog::getExistingDirectory(this, "Choose a games folder");
        if (folder.isEmpty() || !folders->findItems(QDir::toNativeSeparators(folder), Qt::MatchExactly).isEmpty()) return;
        folders->addItem(QDir::toNativeSeparators(folder));
        save();
    });
    connect(removeButton, &QPushButton::clicked, this, [folders, save] {
        delete folders->takeItem(folders->currentRow());
        save();
    });
    games->buttons({addButton, removeButton});
    games->note("Games in " + native(data.roms()) + ", and in folders inside these, are found too. Those in a folder named after their system (\"PSX\", \"Dreamcast\", "
                "\"FBNeo\"...) are always recognized. Removing a folder here doesn't delete any file, and favorites and play time are kept.");

    auto* artwork = new Card("Artwork");
    std::vector<std::pair<QVariant, QString>> kinds;
    for (const auto& kind : artworks()) kinds.emplace_back(kind.id, kind.name);
    artwork->row("Type", choice(kinds, settings.artwork(), [this](const QVariant& id) { settings.setArtwork(id.toString()); emit coversChanged(); }));
    artwork->add(check("Download it as games are shown", settings.downloadCovers(), [this](bool on) { settings.setDownloadCovers(on); emit coversChanged(); }));
    artwork->note("Each system can have artwork of its own, in Filter and artwork.");
    auto* downloads = new Card("For every game at once");
    auto* covers = plainButton("Download artwork");
    connect(covers, &QPushButton::clicked, this, &SettingsDialog::downloadAllCovers);
    auto* cheats = plainButton("Download cheats");
    connect(cheats, &QPushButton::clicked, this, &SettingsDialog::downloadAllCheats);
    auto* retroArch = plainButton("Import RetroArch artwork...");
    connect(retroArch, &QPushButton::clicked, this, &SettingsDialog::importCovers);
    downloads->buttons({covers, cheats});
    downloads->buttons({retroArch});
    auto* page = new QWidget;
    auto* layout = pageLayout(page);
    layout->addWidget(games);
    layout->addLayout(columns({{artwork}, {downloads}}));
    layout->addStretch();
    return scrolling(page);
}

/** A slider from 0 to 100, with its number. */
QWidget* SettingsDialog::percentage(int value, const std::function<void(int)>& change) {
    auto* slider = new QSlider(Qt::Horizontal);
    slider->setRange(0, 100);
    slider->setValue(value);
    auto* number = new QLabel(QString::number(value) + " %");
    number->setMinimumWidth(number->fontMetrics().horizontalAdvance("100 %"));
    connect(slider, &QSlider::valueChanged, this, [this, number, change](int chosen) {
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
QIcon dot(const QColor& color) {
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
    auto* look = new Card("Appearance");
    look->row("Theme", choice({{"system", "Follow system"}, {"dark", "Dark"}, {"light", "Light"}}, settings.theme(), [this](const QVariant& theme) {
        settings.setTheme(theme.toString());
        emit themeChanged();
    }));
    std::vector<std::pair<QVariant, QString>> names;
    std::vector<QColor> samples;
    if (systemHasAccent()) {
        names.emplace_back("system", "Follow system");
        samples.emplace_back();
    }
    for (const auto& [id, name, sample] : accentColors()) {
        names.emplace_back(id, name);
        samples.push_back(sample);
    }
    auto* color = choice(names, settings.accentColor(), [this](const QVariant& id) {
        settings.setAccentColor(id.toString());
        emit themeChanged();
    });
    for (int i = 0; i < color->count(); i++) if (samples[size_t(i)].isValid()) color->setItemIcon(i, dot(samples[size_t(i)]));
    look->row("App color", color);
    look->add(check("Pure black, with the dark theme (for OLED screens)", settings.pureBlack(), [this](bool on) {
        settings.setPureBlack(on);
        emit themeChanged();
    }));
    auto* start = new Card("Start");
    start->row("Start screen", choice({{0, "All games"}, {1, "Favorites"}, {2, "Recent"}, {3, "Most played"}}, settings.startScreen(),
                                     [this](const QVariant& kind) { settings.setStartScreen(kind.toInt()); }));
    start->add(check("Open the last game when the app starts", settings.openLastGame(), [this](bool on) { settings.setOpenLastGame(on); }));
    auto* screenshots = new QLineEdit(QDir::toNativeSeparators(settings.screenshots()));
    screenshots->setReadOnly(true);
    auto* choose = new QPushButton("Choose...");
    auto* usual = new QPushButton("Default");
    for (auto* button : {choose, usual}) button->setAutoDefault(false);
    const auto setScreenshots = [this, screenshots](const QString& folder) {
        settings.setScreenshots(folder);
        screenshots->setText(QDir::toNativeSeparators(settings.screenshots()));
        emit playChanged();
    };
    connect(choose, &QPushButton::clicked, this, [this, setScreenshots] {
        // The nearest one that is there.
        QDir from(settings.screenshots());
        while (!from.exists() && !from.isRoot()) from.setPath(QFileInfo(from.path()).path());
        const auto folder = QFileDialog::getExistingDirectory(this, "Choose the folder for screenshots", from.path());
        if (!folder.isEmpty()) setScreenshots(folder);
    });
    connect(usual, &QPushButton::clicked, this, [setScreenshots] { setScreenshots({}); });
    auto* pictures = new Card("Screenshots folder");
    pictures->add(screenshots);
    pictures->buttons({choose, usual});
    auto* updates = new Card("Updates");
    updates->row("Check for updates", choice({{0, "Never"}, {1, "Daily"}, {7, "Weekly"}, {30, "Monthly"}}, settings.updateDays(),
                                             [this](const QVariant& days) { settings.setUpdateDays(days.toInt()); }));
    auto* now = plainButton("Check now");
    connect(now, &QPushButton::clicked, this, &SettingsDialog::checkForUpdates);
    updates->buttons({now});
    auto* reset = plainButton("Reset all settings...");
    connect(reset, &QPushButton::clicked, this, [this] {
        if (!confirm(this, "Reset all settings", "Set every setting back to its default, the controls and the systems' included?\n\n"
                "Your games folders, favorites, play time, saves and covers are kept.", "Reset")) return;
        emit resetAll();
        // It still shows the old ones.
        close();
    });
    auto* page = new QWidget;
    auto* layout = pageLayout(page);
    layout->addLayout(columns({{look, pictures}, {start, updates}}));
    layout->addStretch();
    layout->addWidget(reset, 0, Qt::AlignLeft);
    return scrolling(page);
}

QWidget* SettingsDialog::gamesPage() {
    auto* fast = new Card("Fast-forward");
    fast->row("Speed", choice({{2, "x2"}, {4, "x4"}, {6, "x6"}, {8, "x8"}}, settings.fastForwardSpeed(),
                              [this](const QVariant& speed) { settings.setFastForwardSpeed(speed.toInt()); }));
    auto* lower = percentage(settings.fastForwardVolume(), [this](int volume) { settings.setFastForwardVolume(volume); });
    lower->setEnabled(settings.fastForwardSound() == "lower");
    fast->row("Sound", choice({{"normal", "Normal"}, {"lower", "Lower volume"}, {"mute", "Mute"}}, settings.fastForwardSound(),
                              [this, lower](const QVariant& sound) {
        settings.setFastForwardSound(sound.toString());
        lower->setEnabled(sound == "lower");
    }));
    fast->row("Lower volume", lower);
    auto* saves = new Card("Autosave");
    saves->add(check("Autosave on exit", settings.autoSave(), [this](bool on) {
        settings.setAutoSave(on);
        if (on) QMessageBox::information(this, "Autosave on exit", text("autosave_import_warning"));
    }));
    saves->note("Games continue from where you left them. Off, they start from the beginning; what you save inside the game is always kept.");
    saves->row("While playing", choice({{0, "Off"}, {5, "Every 5 minutes"}, {10, "Every 10 minutes"}, {15, "Every 15 minutes"},
                                                   {20, "Every 20 minutes"}, {25, "Every 25 minutes"}, {30, "Every 30 minutes"}}, settings.autoSaveMinutes(),
                                                  [this](const QVariant& minutes) { settings.setAutoSaveMinutes(minutes.toInt()); }));
    auto* strength = percentage(settings.rumbleStrength(), [this](int value) { settings.setRumbleStrength(value); });
    strength->setEnabled(settings.rumble());
    auto* rumble = new Card("Gamepad rumble");
    rumble->add(check("Rumble", settings.rumble(), [this, strength](bool on) {
        settings.setRumble(on);
        strength->setEnabled(on);
    }));
    rumble->row("Strength", strength);
    auto* window = new Card("Window");
    window->add(check("Start games in full screen", settings.startFullscreen(), [this](bool on) { settings.setStartFullscreen(on); }));
    window->add(check("Pause on focus loss", settings.pauseInBackground(), [this](bool on) { settings.setPauseInBackground(on); }));
    auto* page = new QWidget;
    auto* layout = pageLayout(page);
    layout->addLayout(columns({{saves, window}, {fast, rumble}}));
    layout->addStretch();
    return scrolling(page);
}

QWidget* SettingsDialog::videoPage() {
    auto* picture = new Card("Picture");
    std::vector<std::pair<QVariant, QString>> filters, qualities;
    for (const auto& [id, name] : videoFilters()) filters.emplace_back(id, name);
    for (int i = 0; i < int(hdQualities().size()); i++) qualities.emplace_back(i, hdQualities()[i]);
    picture->row("Video filter", choice(filters, settings.filter(), [this](const QVariant& filter) { settings.setFilter(filter.toString()); }));
    picture->row("HD mode quality", choice(qualities, settings.hdQuality(), [this](const QVariant& quality) { settings.setHdQuality(quality.toInt()); }));
    picture->add(warningBox(text("video_filter_warning")));
    picture->note("Each system can have a filter of its own, in Filter and artwork.");
    std::vector<std::pair<QVariant, QString>> limits;
    for (const int fps : maxFpsChoices()) limits.emplace_back(fps, maxFpsName(fps));
    auto* rate = new Card("Frame rate");
    rate->row("Max FPS", choice(limits, settings.maxFps(), [this](const QVariant& fps) { settings.setMaxFps(fps.toInt()); }));
    rate->note("30 is lighter and saves battery. Games of these consoles don't go over 60 (a few reach 75): more only makes fast-forward smoother, "
                          "up to what your screen shows. The game's speed never changes.");
    std::vector<std::pair<QVariant, QString>> modes;
    for (int i = 0; i < int(fpsModes().size()); i++) modes.emplace_back(i, fpsModes()[i]);
    rate->row("Show FPS", choice(modes, settings.fpsMode(), [this](const QVariant& mode) { settings.setFpsMode(mode.toInt()); }));
    rate->row("Place of the FPS", choice({{false, "Top left"}, {true, "Top right"}}, settings.fpsOnRight(),
                                         [this](const QVariant& right) { settings.setFpsOnRight(right.toBool()); }));
    auto* sound = new Card("Sound");
    sound->row("Volume", percentage(settings.volume(), [this](int volume) { settings.setVolume(volume); }));
    std::vector<std::pair<QVariant, QString>> inputs {{QString::fromStdString(DEFAULT_MICROPHONE), "Follow system"}, {QString::fromStdString(NO_MICROPHONE), "Off"}};
    for (const auto& name : microphones()) inputs.emplace_back(QString::fromStdString(name), QString::fromStdString(name));
    const auto chosen = settings.microphone();
    if (std::none_of(inputs.begin(), inputs.end(), [&](const auto& input) { return input.first == chosen; })) inputs.emplace_back(chosen, chosen + " (not connected)");
    const auto key = settings.keyboard().of(Action::L2);
    auto* listening = new Card("Microphone");
    listening->row("Microphone", choice(inputs, chosen, [this](const QVariant& name) { settings.setMicrophone(name.toString()); }));
    listening->note("For Nintendo DS games. They only hear it while you hold L2" + (key.empty() ? QString() : " (" + QString::fromStdString(keyName(key.front())) + " on the keyboard)") +
                          ". In Core settings it can stay on, or be a pretend one that blows.");
    auto* page = new QWidget;
    auto* layout = pageLayout(page);
    layout->addLayout(columns({{picture, sound}, {rate, listening}}));
    layout->addStretch();
    return scrolling(page);
}

QWidget* SettingsDialog::bySystemPage() {
    std::vector<ChoiceBox*> filters, kinds;
    const auto box = [&](std::vector<ChoiceBox*>& all, const std::vector<std::pair<QString, QString>>& choices, const QString& name, const QString& now, QGridLayout* grid, int line, const std::function<void(const QString&)>& change) {
        auto* widget = new ChoiceBox;
        if (!name.isEmpty()) widget->setObjectName(name);
        widget->addItem("Default", QString());
        for (const auto& [id, shown] : choices) widget->addItem(shown, id);
        widget->setCurrentIndex(std::max(0, widget->findData(now)));
        connect(widget, &QComboBox::activated, this, [widget, change] { change(widget->currentData().toString()); });
        grid->addWidget(widget, line, &all == &filters ? 2 : 3);
        all.push_back(widget);
    };
    std::vector<std::pair<QString, QString>> artwork;
    for (const auto& kind : artworks()) artwork.emplace_back(kind.id, kind.name);
    std::vector<std::vector<QWidget*>> cards(2);
    std::array<size_t, 2> heights {};
    for (const auto& maker : systemsByMaker()) {
        auto* card = new Card(maker.name);
        // In the shorter column. The title is about as tall as a system.
        const size_t column = heights[1] < heights[0] ? 1 : 0;
        cards[column].push_back(card);
        heights[column] += maker.systems.size() + 2;
        auto* table = new QWidget;
        auto* grid = new QGridLayout(table);
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setVerticalSpacing(5);
        grid->setColumnStretch(1, 1);
        grid->addWidget(noteLabel("Video filter"), 0, 2);
        grid->addWidget(noteLabel("Artwork"), 0, 3);
        card->add(table);
        int line = 1;
        for (const auto* system : maker.systems) {
            auto* picture = new QLabel;
            picture->setPixmap(QIcon(":/systems/" + systemGroup(*system) + ".png").pixmap(QSize(20, 20), devicePixelRatioF()));
            grid->addWidget(picture, line, 0);
            grid->addWidget(new QLabel(systemName(*system)), line, 1);
            const auto dbName = QString::fromStdString(system->dbName);
            box(filters, videoFilters(), "filter:" + dbName, settings.systemFilter(dbName), grid, line, [this, dbName](const QString& id) {
                settings.setSystemFilter(dbName, id);
                emit playChanged();
            });
            box(kinds, artwork, QString(), settings.systemArtwork(dbName), grid, line, [this, dbName](const QString& id) {
                settings.setSystemArtwork(dbName, id);
                emit coversChanged();
            });
            line++;
        }
    }
    auto* content = new QWidget;
    auto* inside = columns(cards);
    inside->setContentsMargins(0, 0, 6, 0);
    content->setLayout(inside);
    auto* resetFilters = plainButton("Reset all video filters...");
    connect(resetFilters, &QPushButton::clicked, this, [this, filters] {
        if (!confirm(this, "Reset all video filters", "Set the video filter of every system back to Default?", "Reset")) return;
        settings.clearSystemFilters();
        for (auto* each : filters) each->setCurrentIndex(0);
        emit playChanged();
    });
    auto* resetArtwork = plainButton("Reset all artwork types...");
    connect(resetArtwork, &QPushButton::clicked, this, [this, kinds] {
        if (!confirm(this, "Reset all artwork types", "Set the artwork type of every system back to Default?", "Reset")) return;
        settings.clearSystemArtworks();
        for (auto* each : kinds) each->setCurrentIndex(0);
        emit coversChanged();
    });
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(warningBox(text("video_filter_warning")));
    layout->addWidget(noteLabel("Default is the filter in Video and sound, and the artwork in Library."));
    layout->addWidget(scrolling(content), 1);
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(resetFilters);
    buttons->addWidget(resetArtwork);
    buttons->addStretch();
    layout->addLayout(buttons);
    return page;
}

QWidget* SettingsDialog::coresPage() {
    auto* page = new QWidget;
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
    // By row; none for the makers' names.
    std::vector<const catalog::GameSystem*> systems;
    for (const auto& maker : systemsByMaker()) {
        auto* title = new QListWidgetItem(maker.name, list);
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
        if (row >= 0 && systems[size_t(row)] != nullptr) showSystem(*systems[size_t(row)], contentLayout);
        contentLayout->addStretch();
        scroll->setWidget(content);
    };
    connect(list, &QListWidget::currentRowChanged, this, show);
    const auto now = std::ranges::find(systems, playing);
    list->setCurrentRow(playing != nullptr && now != systems.end() ? int(now - systems.begin()) : 1);
    layout->addWidget(list);
    layout->addWidget(scroll, 1);
    auto* one = plainButton("Reset this system...");
    connect(one, &QPushButton::clicked, this, [this, systems, list, show] {
        const int row = list->currentRow();
        const auto* system = row >= 0 ? systems[size_t(row)] : nullptr;
        if (system == nullptr || !confirm(this, "Reset this system", "Set the core settings of " + systemName(*system) + " back to their defaults?", "Reset")) return;
        resetSystem(*system);
        show(row);
    });
    auto* all = plainButton("Reset every system...");
    connect(all, &QPushButton::clicked, this, [this, systems, list, show] {
        if (!confirm(this, "Reset every system", "Set the core settings of every system back to their defaults?", "Reset")) return;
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
    for (const auto& each : coreSettings(system)) {
        if (settings.coreChoice(each.key).isEmpty()) continue;
        settings.clearCoreChoice(each.key);
        emit coreOptionChanged(coreId, QString::fromStdString(each.setting.key), QString::fromStdString(each.initial));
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
    if (all.empty()) card->note("It has none.");
    bool anyRestart = false;
    int section = all.empty() ? 0 : all.front().setting.section;

    for (const auto& [setting, values, initial, key] : all) {
        auto current = settings.coreChoice(key).toStdString();
        if (current.empty()) current = initial;
        const auto coreKey = QString::fromStdString(setting.key);
        auto store = [this, key = key, coreId, coreKey, initial = initial](const QString& value) {
            if (value.toStdString() == initial) settings.clearCoreChoice(key);
            else settings.setCoreChoice(key, value);
            emit coreOptionChanged(coreId, coreKey, value);
        };

        if (setting.section != section) {
            section = setting.section;
            card = new Card;
            page->addWidget(card);
        }
        auto name = text(setting.title);
        if (name.isEmpty()) name = coreKey;
        if (setting.needsRestart) {
            name += " *";
            anyRestart = true;
        }
        if (coreoptions::isSwitch(values)) {
            // A single "&" would underline the next letter.
            auto* box = new QCheckBox(QString(name).replace('&', "&&"));
            box->setChecked(current == "enabled");
            connect(box, &QCheckBox::toggled, this, [store](bool on) { store(on ? "enabled" : "disabled"); });
            card->add(box);
            if (const auto cache = lemuroid::saves::shaderCache(core->id); cache && cache->option == setting.key) addShaderCache(core->id, box, card);
        } else {
            auto* choice = new ChoiceBox;
            for (const auto& value : values) {
                QString title;
                for (const auto& named : setting.values) if (named.key == value) title = text(named.title);
                if (title.isEmpty()) {
                    title = QString::fromStdString(value);
                    title.replace('_', ' ');
                    if (!title.isEmpty()) title[0] = title[0].toUpper();
                }
                choice->addItem(title, QString::fromStdString(value));
            }
            choice->setCurrentIndex(coreoptions::currentIndex(values, current));
            connect(choice, &QComboBox::activated, this, [this, choice, store, coreId, raises = setting.raisesResolution, last = choice->currentIndex()](int index) mutable {
                store(choice->currentData().toString());
                if (raises && index > 0 && index != last) askForFilter(coreId.toStdString());
                last = index;
            });
            card->row(QString(name).replace('&', "&&"), choice);
        }
        if (setting.description) if (const auto more = text(*setting.description); !more.isEmpty()) card->add(warningBox(more));
    }
    if (anyRestart) {
        page->addWidget(warningBox("* Needs a game restart"));
    }
}

void SettingsDialog::askForFilter(const std::string& coreId) {
    std::vector<QString> systems;
    QStringList names;
    QString chosen;
    for (const auto* system : catalog::systemsForCore(coreId)) {
        const auto id = QString::fromStdString(system->dbName);
        const auto own = settings.systemFilter(id);
        const auto filter = own.isEmpty() ? settings.filter() : own;
        if (filter == "smooth" || filter == "sharp") continue;
        systems.push_back(id);
        names << systemName(*system);
        // Not one of the automatic ones: the user wanted it.
        if (filter != "auto" && filter != "hd" && chosen.isEmpty()) {
            for (const auto& [each, name] : videoFilters()) if (each == filter) chosen = name;
        }
    }
    if (systems.empty()) return;
    auto message = text(chosen.isEmpty() ? "video_filter_resolution_message" : "video_filter_resolution_message_chosen");
    if (!chosen.isEmpty()) message.replace("%1$s", chosen).replace("%2$s", names.join(", "));
    else message.replace("%1$s", names.join(", "));
    const int choice = choose(this, "Video filter", message, {"Smooth", "Sharp"}, "Keep it");
    if (choice < 0) return;
    const QString filter = choice == 0 ? "smooth" : "sharp";
    for (const auto& id : systems) {
        settings.setSystemFilter(id, filter);
        if (auto* box = findChild<QComboBox*>("filter:" + id)) box->setCurrentIndex(box->findData(filter));
    }
    emit playChanged();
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
        button->setText(size > 0 ? "Delete the shader cache (" + QLocale().formattedDataSize(size, 1, QLocale::DataSizeTraditionalFormat) + ")" : "The shader cache is empty");
        button->setEnabled(size > 0 && !busy);
    };
    const auto clear = [this, folder, busy, refresh] {
        // A game has it open: it goes when the next one starts.
        if (busy) return;
        if (QDir(folder).exists() && !QDir(folder).removeRecursively()) warn(this, "The shader cache couldn't be deleted:\n" + QDir::toNativeSeparators(folder));
        refresh();
    };
    connect(button, &QPushButton::clicked, this, clear);
    connect(on, &QCheckBox::toggled, this, [clear](bool checked) { if (!checked) clear(); });
    refresh();
    card->buttons({button});
    if (busy) card->note("Close the game to delete it.");
}

QWidget* SettingsDialog::biosPage() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(noteLabel("Put them in " + native(data.bios()) + ", or anywhere in your games folders: they're copied when the library is scanned. "
                           "Only some systems need them."));
    auto* tree = new QTreeWidget;
    tree->setHeaderLabels({"File", "For", "Description", ""});
    tree->setRootIsDecorated(false);
    tree->setObjectName("files");
    tree->setSelectionMode(QAbstractItemView::NoSelection);
    const auto& all = lemuroid::bios::supportedBios();
    const auto detected = lemuroid::bios::detected(data.bios());
    for (size_t i = 0; i < all.size(); i++) {
        const auto* system = catalog::findSystemById(all[i].systemId);
        auto* item = new QTreeWidgetItem(tree, {QString::fromStdString(all[i].displayName()), system != nullptr ? systemName(*system) : QString(),
                                                QString::fromStdString(all[i].description), detected[i] ? "Found" : "Missing"});
        if (detected[i]) item->setForeground(3, QColor(70, 170, 90));
        else item->setForeground(3, palette().color(QPalette::PlaceholderText));
    }
    // The description takes what the others leave.
    auto* header = tree->header();
    header->setStretchLastSection(false);
    for (int column = 0; column < 4; column++) header->setSectionResizeMode(column, column == 2 ? QHeaderView::Stretch : QHeaderView::ResizeToContents);
    layout->addWidget(tree, 1);
    auto* open = new QPushButton("Open the BIOS folder");
    connect(open, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdString(data.bios()))); });
    layout->addWidget(open, 0, Qt::AlignLeft);
    return page;
}

} // namespace app
