// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "settingsdialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QStackedWidget>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>
#include <QWheelEvent>

#include "bios/bios.h"
#include "coreoptions/coreoptions.h"
#include "covers.h"
#include "texts.h"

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

const QStringList& fpsModes() {
    static const QStringList names = {"Off", "FPS and speed", "Detailed"};
    return names;
}

namespace {

QString native(const std::string& path) { return QDir::toNativeSeparators(QString::fromStdString(path)); }

QLabel* note(const QString& text) {
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    label->setForegroundRole(QPalette::PlaceholderText);
    return label;
}

/** A drop-down list in a scrolling page: the wheel scrolls the page, instead of changing the choice. */
class ChoiceBox : public QComboBox {
public:
    ChoiceBox() { setFocusPolicy(Qt::StrongFocus); }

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

} // namespace

SettingsDialog::SettingsDialog(Settings& settings, const DataFolder& data, const std::vector<Controls::Gamepad>& gamepads,
                               QWidget* parent)
        : QDialog(parent), settings(settings), data(data), controlsPage(new ControlsPage(settings, gamepads)) {
    setWindowTitle("Settings");
    resize(820, 560);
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
    add("Systems", systemsPage());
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
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(new QLabel("<b>Games folders</b>"));
    auto* folders = new QListWidget;
    for (const auto& folder : settings.gameFolders()) folders->addItem(QDir::toNativeSeparators(folder));
    layout->addWidget(folders, 1);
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
    auto* row = new QHBoxLayout;
    row->addWidget(addButton);
    row->addWidget(removeButton);
    row->addStretch();
    layout->addLayout(row);
    layout->addWidget(note("Folders inside are included. Games in a folder named after their system (\"PSX\", \"Dreamcast\", \"FBNeo\"...) are "
                           "always recognized. Removing a folder here doesn't delete any file, and favorites and play time are kept."));
    layout->addSpacing(8);
    std::vector<std::pair<QVariant, QString>> kinds;
    for (const auto& kind : artworks()) kinds.emplace_back(kind.id, kind.name);
    auto* artwork = new QHBoxLayout;
    artwork->addWidget(new QLabel("Artwork"));
    artwork->addWidget(choice(kinds, settings.artwork(), [this](const QVariant& id) { settings.setArtwork(id.toString()); emit coversChanged(); }));
    artwork->addStretch();
    layout->addLayout(artwork);
    layout->addWidget(check("Download it as games are shown", settings.downloadCovers(), [this](bool on) { settings.setDownloadCovers(on); emit coversChanged(); }));
    auto* all = new QPushButton("Download it for every game");
    all->setAutoDefault(false);
    connect(all, &QPushButton::clicked, this, &SettingsDialog::downloadAllCovers);
    layout->addWidget(all, 0, Qt::AlignLeft);
    return page;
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
    auto* box = new QComboBox;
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

QWidget* SettingsDialog::generalPage() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    auto* form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->addRow("Theme", choice({{"system", "Follow system"}, {"dark", "Dark"}, {"light", "Light"}}, settings.theme(), [this](const QVariant& theme) {
        settings.setTheme(theme.toString());
        emit themeChanged();
    }));
    form->addRow("Start screen", choice({{0, "All games"}, {1, "Favorites"}, {2, "Recent"}}, settings.startScreen(),
                                        [this](const QVariant& kind) { settings.setStartScreen(kind.toInt()); }));
    form->addRow("", check("Open the last game when the app starts", settings.openLastGame(), [this](bool on) { settings.setOpenLastGame(on); }));
    form->addRow("Check for updates", choice({{0, "Never"}, {1, "Daily"}, {7, "Weekly"}, {30, "Monthly"}}, settings.updateDays(),
                                             [this](const QVariant& days) { settings.setUpdateDays(days.toInt()); }));
    layout->addLayout(form);
    auto* now = new QPushButton("Check now");
    now->setAutoDefault(false);
    connect(now, &QPushButton::clicked, this, &SettingsDialog::checkForUpdates);
    layout->addWidget(now, 0, Qt::AlignLeft);
    layout->addStretch();
    auto* reset = new QPushButton("Reset all settings...");
    reset->setAutoDefault(false);
    connect(reset, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, "Reset all settings", "Set every setting back to its default, the controls and the systems' included?\n\n"
                "Your games folders, favorites, play time, saves and covers are kept.") != QMessageBox::Yes) return;
        emit resetAll();
        // It still shows the old ones.
        close();
    });
    layout->addWidget(reset, 0, Qt::AlignLeft);
    return page;
}

QWidget* SettingsDialog::gamesPage() {
    auto* page = new QWidget;
    auto* form = new QFormLayout(page);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    form->addRow("Fast-forward speed", choice({{2, "x2"}, {4, "x4"}, {6, "x6"}, {8, "x8"}}, settings.fastForwardSpeed(),
                                              [this](const QVariant& speed) { settings.setFastForwardSpeed(speed.toInt()); }));
    auto* lower = percentage(settings.fastForwardVolume(), [this](int volume) { settings.setFastForwardVolume(volume); });
    lower->setEnabled(settings.fastForwardSound() == "lower");
    form->addRow("Sound in fast-forward", choice({{"normal", "Normal"}, {"lower", "Lower volume"}, {"mute", "Mute"}}, settings.fastForwardSound(),
                                                 [this, lower](const QVariant& sound) {
        settings.setFastForwardSound(sound.toString());
        lower->setEnabled(sound == "lower");
    }));
    form->addRow("Lower volume", lower);
    form->addRow("", check("Autosave on exit", settings.autoSave(), [this](bool on) { settings.setAutoSave(on); }));
    form->addRow("", note("Games continue from where you left them. Off, they start from the beginning; what you save inside the game is always kept."));
    form->addRow("Autosave while playing", choice({{0, "Off"}, {5, "Every 5 minutes"}, {10, "Every 10 minutes"}, {15, "Every 15 minutes"},
                                                   {20, "Every 20 minutes"}, {25, "Every 25 minutes"}, {30, "Every 30 minutes"}}, settings.autoSaveMinutes(),
                                                  [this](const QVariant& minutes) { settings.setAutoSaveMinutes(minutes.toInt()); }));
    form->addRow("", check("Rumble", settings.rumble(), [this](bool on) { settings.setRumble(on); }));
    form->addRow("", check("Pause when another window is in front", settings.pauseInBackground(), [this](bool on) { settings.setPauseInBackground(on); }));
    return page;
}

QWidget* SettingsDialog::videoPage() {
    auto* page = new QWidget;
    auto* form = new QFormLayout(page);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    std::vector<std::pair<QVariant, QString>> filters, qualities;
    for (const auto& [id, name] : videoFilters()) filters.emplace_back(id, name);
    for (int i = 0; i < int(hdQualities().size()); i++) qualities.emplace_back(i, hdQualities()[i]);
    form->addRow("Video filter", choice(filters, settings.filter(), [this](const QVariant& filter) { settings.setFilter(filter.toString()); }));
    form->addRow("HD mode quality", choice(qualities, settings.hdQuality(), [this](const QVariant& quality) { settings.setHdQuality(quality.toInt()); }));
    form->addRow("", note("Each system can have a filter of its own, in Systems."));
    form->addRow("", check("Start games in full screen", settings.startFullscreen(), [this](bool on) { settings.setStartFullscreen(on); }));
    form->addRow("", check("30 FPS mode: lighter, and saves battery", settings.halfFrameRate(), [this](bool on) { settings.setHalfFrameRate(on); }));
    std::vector<std::pair<QVariant, QString>> modes;
    for (int i = 0; i < int(fpsModes().size()); i++) modes.emplace_back(i, fpsModes()[i]);
    form->addRow("Show FPS", choice(modes, settings.fpsMode(), [this](const QVariant& mode) { settings.setFpsMode(mode.toInt()); }));
    form->addRow("Place of the FPS", choice({{false, "Top left"}, {true, "Top right"}}, settings.fpsOnRight(),
                                            [this](const QVariant& right) { settings.setFpsOnRight(right.toBool()); }));
    form->addRow("Volume", percentage(settings.volume(), [this](int volume) { settings.setVolume(volume); }));
    return page;
}

QWidget* SettingsDialog::systemsPage() {
    auto* page = new QWidget;
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* list = new QListWidget;
    list->setFixedWidth(210);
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
    connect(list, &QListWidget::currentRowChanged, this, [this, scroll, systems](int row) {
        auto* content = new QWidget;
        auto* contentLayout = new QVBoxLayout(content);
        if (row >= 0 && systems[size_t(row)] != nullptr) showSystem(*systems[size_t(row)], contentLayout);
        contentLayout->addStretch();
        scroll->setWidget(content);
    });
    list->setCurrentRow(1);
    layout->addWidget(list);
    layout->addWidget(scroll, 1);
    return page;
}

void SettingsDialog::showSystem(const catalog::GameSystem& system, QVBoxLayout* page) {
    const auto& config = system.cores.front();
    const auto* core = catalog::findCore(config.coreId);
    if (core == nullptr) return;
    const auto coreId = QString::fromStdString(core->id);
    page->addWidget(new QLabel("<b>" + systemName(system).toHtmlEscaped() + "</b>"));

    const auto dbName = QString::fromStdString(system.dbName);
    auto* filter = new ChoiceBox;
    QString general;
    for (const auto& [id, name] : videoFilters()) if (id == settings.filter()) general = name;
    filter->addItem("Default (" + general + ")", QString());
    for (const auto& [id, name] : videoFilters()) filter->addItem(name, id);
    filter->setCurrentIndex(std::max(0, filter->findData(settings.systemFilter(dbName))));
    connect(filter, &QComboBox::activated, this, [this, filter, dbName] {
        settings.setSystemFilter(dbName, filter->currentData().toString());
        emit playChanged();
    });
    auto* filterRow = new QHBoxLayout;
    filterRow->addWidget(new QLabel("Video filter"), 1);
    filterRow->addWidget(filter);
    page->addLayout(filterRow);
    if (!config.exposedSettings.empty() || !config.exposedAdvancedSettings.empty()) {
        auto* line = new QFrame;
        line->setFrameShape(QFrame::HLine);
        line->setForegroundRole(QPalette::Mid);
        page->addWidget(line);
    }

    const auto known = coreoptions::snapshotOptions(core->id, snapshot());
    const auto defaults = coreoptions::lemuroidDefaults(core->id, system.id);
    std::vector<catalog::ExposedSetting> all = config.exposedSettings;
    all.insert(all.end(), config.exposedAdvancedSettings.begin(), config.exposedAdvancedSettings.end());
    bool anyRestart = false;
    int section = all.empty() ? 0 : all.front().section;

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

        const auto key = QString::fromStdString(coreoptions::preferenceKey(setting.key, core->coreName));
        const auto initial = coreoptions::defaultValue(values, ownDefault, coreDefault, values.front());
        auto current = settings.coreChoice(key).toStdString();
        if (current.empty()) current = initial;
        const auto coreKey = QString::fromStdString(setting.key);
        auto store = [this, key, coreId, coreKey, initial](const QString& value) {
            if (value.toStdString() == initial) settings.clearCoreChoice(key);
            else settings.setCoreChoice(key, value);
            emit coreOptionChanged(coreId, coreKey, value);
        };

        if (setting.section != section) {
            section = setting.section;
            auto* line = new QFrame;
            line->setFrameShape(QFrame::HLine);
            line->setForegroundRole(QPalette::Mid);
            page->addWidget(line);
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
            page->addWidget(box);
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
            connect(choice, &QComboBox::activated, this, [choice, store] { store(choice->currentData().toString()); });
            auto* row = new QHBoxLayout;
            row->addWidget(new QLabel(name), 1);
            row->addWidget(choice);
            page->addLayout(row);
        }
        if (setting.description) if (const auto more = text(*setting.description); !more.isEmpty()) page->addWidget(note(more));
    }
    if (anyRestart) {
        page->addSpacing(8);
        page->addWidget(note("* Needs a game restart"));
    }
}

QWidget* SettingsDialog::biosPage() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->addWidget(note("Put them in " + native(data.bios()) + ", or anywhere in your games folders: they're copied when the library is refreshed. "
                           "Only some systems need them."));
    auto* tree = new QTreeWidget;
    tree->setHeaderLabels({"File", "For", "Description", ""});
    tree->setRootIsDecorated(false);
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
    for (int column = 0; column < 4; column++) tree->resizeColumnToContents(column);
    layout->addWidget(tree, 1);
    auto* open = new QPushButton("Open the BIOS folder");
    connect(open, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdString(data.bios()))); });
    layout->addWidget(open, 0, Qt::AlignLeft);
    return page;
}

} // namespace app
