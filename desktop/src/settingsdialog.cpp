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
#include <QFontDatabase>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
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
#include "texts.h"

namespace catalog = lemuroid::catalog;
namespace coreoptions = lemuroid::coreoptions;

namespace app {

const char* const KEYS_HELP =
    "Arrows        D-pad (stick on N64, 3DS, Dreamcast)\n"
    "Z X A S       B A Y X\n"
    "Q W, 1 2      L R, L2 R2\n"
    "3 4           L3 R3\n"
    "Enter         Start\n"
    "Right Shift   Select\n"
    "I J K L       The other of D-pad and left stick\n"
    "Numpad 8462   Right stick, N64 C buttons\n"
    "Mouse         Touch screen\n"
    "\n"
    "Space (hold)  Fast-forward\n"
    "P             Pause\n"
    "F2            Next video filter\n"
    "F3            FPS\n"
    "F5, F8        Save state, load state\n"
    "F6            Next disc\n"
    "F7            Next state slot\n"
    "F9            Reset the game\n"
    "F11           Full screen\n"
    "Esc           Leave full screen\n"
    "\n"
    "DOS games get every key: hold Ctrl for the ones above.\n"
    "Gamepads work when plugged in, before or during a game.";

const std::vector<std::pair<QString, QString>>& videoFilters() {
    static const std::vector<std::pair<QString, QString>> filters = {
        {"auto", "Auto"}, {"hd", "HD mode"}, {"crt", "CRT"}, {"lcd", "LCD"}, {"smooth", "Smooth"}, {"sharp", "Sharp"}, {"scale2x", "Scale2x"},
    };
    return filters;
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

SettingsDialog::SettingsDialog(Settings& settings, const DataFolder& data, QWidget* parent)
        : QDialog(parent), settings(settings), data(data) {
    setWindowTitle("Settings");
    resize(820, 560);
    auto* pages = new QStackedWidget;
    auto* names = new QListWidget;
    names->setFixedWidth(150);
    names->setObjectName("sidebar");
    auto add = [&](const QString& name, QWidget* page) {
        names->addItem(name);
        pages->addWidget(page);
    };
    add("Library", libraryPage());
    add("Video and sound", videoPage());
    add("Systems", systemsPage());
    add("BIOS files", biosPage());
    add("Controls", controlsPage());
    connect(names, &QListWidget::currentRowChanged, pages, &QStackedWidget::setCurrentIndex);
    names->setCurrentRow(0);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
    auto* middle = new QHBoxLayout;
    middle->addWidget(names);
    middle->addWidget(pages, 1);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(middle, 1);
    layout->addWidget(buttons);
}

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
    auto* covers = new QCheckBox("Download covers");
    covers->setChecked(settings.downloadCovers());
    connect(covers, &QCheckBox::toggled, this, [this](bool on) { settings.setDownloadCovers(on); emit coversChanged(); });
    layout->addSpacing(8);
    layout->addWidget(covers);
    return page;
}

QWidget* SettingsDialog::videoPage() {
    auto* page = new QWidget;
    auto* form = new QFormLayout(page);
    auto* filter = new QComboBox;
    for (const auto& [id, name] : videoFilters()) filter->addItem(name, id);
    filter->setCurrentIndex(std::max(0, filter->findData(settings.filter())));
    connect(filter, &QComboBox::activated, this, [this, filter] { settings.setFilter(filter->currentData().toString()); emit filterChanged(); });
    form->addRow("Video filter", filter);

    auto check = [&](const QString& name, bool value, auto change) {
        auto* box = new QCheckBox(name);
        box->setChecked(value);
        connect(box, &QCheckBox::toggled, this, change);
        form->addRow("", box);
    };
    check("Start games in full screen", settings.startFullscreen(), [this](bool on) { settings.setStartFullscreen(on); });
    check("Show FPS", settings.showFps(), [this](bool on) { settings.setShowFps(on); emit showFpsChanged(); });
    check("Pause when another window is in front", settings.pauseInBackground(), [this](bool on) { settings.setPauseInBackground(on); });

    auto* volume = new QSlider(Qt::Horizontal);
    volume->setRange(0, 100);
    volume->setValue(settings.volume());
    auto* number = new QLabel(QString::number(settings.volume()) + " %");
    number->setMinimumWidth(number->fontMetrics().horizontalAdvance("100 %"));
    connect(volume, &QSlider::valueChanged, this, [this, number](int value) {
        number->setText(QString::number(value) + " %");
        settings.setVolume(value);
        emit volumeChanged(value);
    });
    auto* row = new QHBoxLayout;
    row->addWidget(volume, 1);
    row->addWidget(number);
    form->addRow("Volume", row);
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
    std::vector<const catalog::GameSystem*> systems;
    for (const auto* system : catalog::visibleSystems()) {
        const auto& config = system->cores.front();
        if (config.exposedSettings.empty() && config.exposedAdvancedSettings.empty()) continue;
        systems.push_back(system);
        list->addItem(new QListWidgetItem(QIcon(":/systems/" + systemGroup(*system) + ".png"), systemName(*system)));
    }
    connect(list, &QListWidget::currentRowChanged, this, [this, scroll, systems](int row) {
        auto* content = new QWidget;
        auto* contentLayout = new QVBoxLayout(content);
        if (row >= 0) showSystem(*systems[size_t(row)], contentLayout);
        contentLayout->addStretch();
        scroll->setWidget(content);
    });
    list->setCurrentRow(0);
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

QWidget* SettingsDialog::controlsPage() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    auto* keys = new QLabel(KEYS_HELP);
    keys->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    layout->addWidget(keys);
    layout->addStretch();
    return page;
}

} // namespace app
