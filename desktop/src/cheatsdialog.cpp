// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "cheatsdialog.h"

#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollBar>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>

namespace cheats = lemuroid::cheats;

namespace app {

namespace {

constexpr int NUMBER_ROLE = Qt::UserRole;
constexpr qint64 LARGEST_FILE = 4 * 1024 * 1024;

QLabel* warning() {
    auto* label = new QLabel("Cheats can corrupt your saves. Make a save state before turning one on.\n"
                             "It is recommended to turn on only one at a time. Some cheats may stay active until you restart the game.");
    label->setObjectName("cheatsWarning");
    label->setWordWrap(true);
    label->setFrameShape(QFrame::StyledPanel);
    label->setContentsMargins(8, 6, 8, 6);
    return label;
}

QLineEdit* searchLine() {
    auto* line = new QLineEdit;
    line->setPlaceholderText("Search");
    line->setClearButtonEnabled(true);
    return line;
}

QTreeWidget* cheatTree(int columns) {
    auto* tree = new QTreeWidget;
    tree->setColumnCount(columns);
    tree->setHeaderHidden(true);
    tree->setRootIsDecorated(false);
    tree->setIndentation(0);
    tree->setUniformRowHeights(columns == 1);
    tree->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    return tree;
}

QDialogButtonBox* closeButton(QDialog* dialog) {
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    // Enter in the search line would close the window.
    buttons->button(QDialogButtonBox::Close)->setAutoDefault(false);
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    return buttons;
}

bool contains(const CheatList& list, const cheats::Cheat& cheat) {
    return std::ranges::any_of(list, [&](const auto& other) { return cheats::sameCheat(other, cheat); });
}

/** A cheat's name and code, typed by the user. */
bool ask(QWidget* parent, const QString& title, cheats::Cheat& cheat) {
    QDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.resize(420, 300);
    auto* name = new QLineEdit(QString::fromStdString(cheat.description));
    auto* code = new QPlainTextEdit;
    code->setObjectName("cheatCode");
    code->setPlaceholderText("One code per line");
    code->setTabChangesFocus(true);
    QStringList lines;
    for (const auto& line : cheats::codeLines(cheat.code)) lines << QString::fromStdString(line);
    code->setPlainText(lines.join('\n'));
    auto* problem = new QLabel;
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    auto* form = new QFormLayout(&dialog);
    form->addRow("Name", name);
    form->addRow("Code", code);
    form->addRow("", problem);
    form->addRow(buttons);
    auto typed = [&] { return cheats::codeFromLines(code->toPlainText().toStdString()); };
    auto check = [&] {
        const auto text = typed();
        const bool valid = !text.empty() && cheats::isValidCode(text);
        problem->setText(text.empty() || valid ? "" : "Not a valid cheat code");
        buttons->button(QDialogButtonBox::Ok)->setEnabled(valid);
    };
    QObject::connect(code, &QPlainTextEdit::textChanged, &dialog, check);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    check();
    if (dialog.exec() != QDialog::Accepted) return false;
    cheat.code = typed();
    cheat.description = cheats::cleanDescription(name->text().toStdString());
    // As on Android: one without a name is called by its code.
    if (cheat.description.empty()) cheat.description = cheats::codeLines(cheat.code).front();
    return true;
}

} // namespace

CheatsDialog::CheatsDialog(CheatStore& store, CheatList& on, const QString& gamePage, QWidget* parent)
        : QDialog(parent), store(store), on(on) {
    setWindowTitle("Cheats");
    resize(640, 600);
    search = searchLine();
    tree = cheatTree(1);
    tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    tree->setContextMenuPolicy(Qt::CustomContextMenu);
    message = new QLabel;
    message->setWordWrap(true);
    message->setObjectName("cheatsMessage");

    auto button = [this](const QString& name, auto action) {
        auto* made = new QPushButton(name);
        made->setAutoDefault(false);
        connect(made, &QPushButton::clicked, this, action);
        return made;
    };
    addButton = button("Add...", &CheatsDialog::add);
    editButton = button("Edit...", &CheatsDialog::edit);
    removeButton = button("Delete", &CheatsDialog::remove);
    importButton = button("Import...", &CheatsDialog::importFile);
    exportButton = button("Export...", &CheatsDialog::exportFile);
    restoreButton = button("Restore RetroArch cheats", [this] {
        restoreButton->setEnabled(false);
        message->setText("Looking for cheats...");
        this->store.restore();
    });
    restoreButton->setToolTip("Brings back the database's cheats you deleted. Yours aren't touched.");
    retryButton = button("Try again", [this] {
        retryButton->hide();
        message->setText("Looking for cheats...");
        this->store.load();
    });
    retryButton->hide();
    auto* own = new QHBoxLayout;
    for (auto* one : {addButton, editButton, removeButton, importButton, exportButton}) own->addWidget(one);
    own->addStretch();
    auto* online = new QHBoxLayout;
    online->addWidget(restoreButton);
    online->addWidget(button("Find more on GameHacking.org", [gamePage] { QDesktopServices::openUrl(QUrl(gamePage)); }));
    online->addStretch();
    auto* news = new QHBoxLayout;
    news->addWidget(message, 1);
    news->addWidget(retryButton);
    auto* bottom = new QHBoxLayout;
    auto* credit = new QLabel("RetroArch cheats: libretro's database, CC BY-SA 4.0");
    credit->setForegroundRole(QPalette::PlaceholderText);
    bottom->addWidget(credit, 1);
    bottom->addWidget(closeButton(this));

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(warning());
    layout->addWidget(search);
    layout->addWidget(tree, 1);
    layout->addLayout(news);
    layout->addLayout(own);
    layout->addLayout(online);
    layout->addLayout(bottom);

    connect(search, &QLineEdit::textChanged, this, &CheatsDialog::filter);
    connect(tree, &QTreeWidget::itemChanged, this, &CheatsDialog::toggled);
    connect(tree, &QTreeWidget::itemSelectionChanged, this, &CheatsDialog::updateButtons);
    connect(tree, &QWidget::customContextMenuRequested, this, &CheatsDialog::menu);
    connect(&store, &CheatStore::loaded, this, [this] {
        ready = true;
        message->clear();
        show();
    });
    connect(&store, &CheatStore::failed, this, [this](const QString& problem) {
        message->setText(problem);
        retryButton->setVisible(!ready);
        updateButtons();
    });
    connect(&store, &CheatStore::restored, this, [this](int count) {
        show();
        message->setText(count == 0 ? QString("All of RetroArch's cheats are already here.") : count == 1 ? QString("Restored 1 cheat.") : QString("Restored %1 cheats.").arg(count));
    });
    updateButtons();
    message->setText("Looking for cheats...");
    store.load();
}

void CheatsDialog::show() {
    const QSignalBlocker quiet(tree);
    const int scrolled = tree->verticalScrollBar()->value();
    tree->clear();
    const auto& list = store.cheats();
    for (const bool own : {true, false}) {
        std::vector<int> numbers;
        for (size_t i = 0; i < list.size(); i++) if (list[i].custom == own) numbers.push_back(int(i));
        if (numbers.empty()) continue;
        std::ranges::stable_sort(numbers, [&](int a, int b) { return list[size_t(a)].pinned && !list[size_t(b)].pinned; });
        auto* section = new QTreeWidgetItem(tree, {own ? "Your cheats" : "RetroArch database"});
        section->setFlags(Qt::ItemIsEnabled);
        auto font = section->font(0);
        font.setBold(true);
        section->setFont(0, font);
        for (const int number : numbers) {
            const auto& cheat = list[size_t(number)];
            auto* item = new QTreeWidgetItem(section, {(cheat.pinned ? QString("\u2605 ") : QString()) + QString::fromStdString(cheat.description)});
            item->setData(0, NUMBER_ROLE, number);
            item->setCheckState(0, contains(on, cheat) ? Qt::Checked : Qt::Unchecked);
            // Some have thousands of lines.
            item->setToolTip(0, QString::fromStdString(cheat.code.substr(0, 300)).replace('+', '\n').toHtmlEscaped().replace('\n', "<br>") +
                                (cheat.code.size() > 300 ? "..." : ""));
        }
        section->setExpanded(true);
    }
    if (list.empty()) message->setText("No cheats found for this game. You can add your own.");
    filter();
    updateButtons();
    // Where it was: the list may be long.
    tree->doItemsLayout();
    tree->verticalScrollBar()->setValue(scrolled);
}

void CheatsDialog::filter() {
    for (int i = 0; i < tree->topLevelItemCount(); i++) {
        auto* section = tree->topLevelItem(i);
        int shown = 0;
        for (int j = 0; j < section->childCount(); j++) {
            const bool matches = section->child(j)->text(0).contains(search->text().trimmed(), Qt::CaseInsensitive);
            section->child(j)->setHidden(!matches);
            // What isn't seen isn't deleted.
            if (!matches) section->child(j)->setSelected(false);
            shown += matches;
        }
        section->setHidden(shown == 0);
    }
}

void CheatsDialog::updateButtons() {
    const auto count = tree->selectedItems().size();
    addButton->setEnabled(ready);
    importButton->setEnabled(ready);
    exportButton->setEnabled(ready && !store.cheats().empty());
    editButton->setEnabled(ready && count == 1);
    removeButton->setEnabled(ready && count > 0);
    restoreButton->setEnabled(ready && store.inDatabase());
}

void CheatsDialog::toggled(QTreeWidgetItem* item) {
    const auto number = item->data(0, NUMBER_ROLE);
    if (!number.isValid()) return;
    const auto& cheat = store.cheats()[size_t(number.toInt())];
    const bool was = contains(on, cheat), is = item->checkState(0) == Qt::Checked;
    if (was == is) return;
    if (is) on.push_back(cheat);
    else std::erase_if(on, [&](const auto& other) { return cheats::sameCheat(other, cheat); });
    emit changed();
}

CheatList CheatsDialog::selected() const {
    CheatList list;
    for (const auto* item : tree->selectedItems()) list.push_back(store.cheats()[size_t(item->data(0, NUMBER_ROLE).toInt())]);
    return list;
}

void CheatsDialog::menu(const QPoint& place) {
    const auto chosen = selected();
    if (!ready || chosen.empty()) return;
    const bool pinned = std::ranges::all_of(chosen, [](const auto& cheat) { return cheat.pinned; });
    QMenu menu;
    menu.addAction(pinned ? "Unpin" : "Pin to top", this, [&] { change(cheats::setPinned(store.cheats(), chosen, !pinned)); });
    if (chosen.size() == 1) menu.addAction("Edit...", this, &CheatsDialog::edit);
    menu.addAction("Delete", this, &CheatsDialog::remove);
    menu.exec(tree->viewport()->mapToGlobal(place));
}

void CheatsDialog::change(CheatList list) {
    message->setText(store.change(std::move(list)) ? "" : "The cheats couldn't be saved. They'll be here until the game is closed.");
    show();
    // Deleted ones can't stay on.
    if (std::erase_if(on, [this](const auto& cheat) { return !contains(store.cheats(), cheat); }) > 0) emit changed();
}

void CheatsDialog::add() {
    cheats::Cheat cheat;
    cheat.custom = true;
    if (!ask(this, "Add cheat", cheat)) return;
    auto list = store.cheats();
    if (contains(list, cheat)) return message->setText("This cheat is already here.");
    list.push_back(std::move(cheat));
    // The new one is seen.
    search->clear();
    change(std::move(list));
    tree->scrollToTop();
}

void CheatsDialog::edit() {
    const auto chosen = selected();
    if (chosen.size() != 1) return;
    auto edited = chosen.front();
    if (!ask(this, "Edit cheat", edited)) return;
    const auto before = on;
    for (auto& cheat : on) if (cheats::sameCheat(cheat, chosen.front())) cheat = edited;
    change(cheats::editCheat(store.cheats(), chosen.front(), edited));
    if (contains(before, chosen.front())) emit changed();
}

void CheatsDialog::remove() {
    const auto chosen = selected();
    if (chosen.empty()) return;
    const bool own = std::ranges::any_of(chosen, [](const auto& cheat) { return cheat.custom; });
    const auto what = chosen.size() == 1 ? "\"" + QString::fromStdString(chosen.front().description) + "\"" : QString("the %1 selected cheats").arg(chosen.size());
    if (QMessageBox::question(this, "Delete", "Delete " + what + "?\n" +
            (own ? "Cheats you added or imported can't be restored." : "You can bring them back with Restore RetroArch cheats.")) != QMessageBox::Yes) return;
    change(cheats::removeCheats(store.cheats(), chosen));
}

void CheatsDialog::importFile() {
    const auto path = QFileDialog::getOpenFileName(this, "Import cheats", {}, "Cheats (*.cht *.cheats *.cheat *.xml);;All files (*)");
    if (path.isEmpty()) return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return message->setText("This file can't be read: " + file.errorString());
    const auto result = file.size() <= LARGEST_FILE ? cheats::importCheats(file.readAll().toStdString()) : cheats::ImportResult {};
    if (result.cheats.empty()) return message->setText("No valid cheat codes found in this file.");
    int added = 0;
    auto list = cheats::addImported(store.cheats(), result.cheats, added);
    if (added == 0) return message->setText("No new cheats found in this file.");
    search->clear();
    change(std::move(list));
    tree->scrollToTop();
    if (!message->text().isEmpty()) return;
    message->setText((added == 1 ? QString("Imported 1 cheat.") : QString("Imported %1 cheats.").arg(added)) +
                     (result.skipped > 0 ? QString(" Skipped %1 that aren't valid codes.").arg(result.skipped) : QString()));
}

void CheatsDialog::exportFile() {
    const auto path = QFileDialog::getSaveFileName(this, "Export cheats", QDir::homePath() + '/' + store.fileName(), "Cheats (*.cht)");
    if (path.isEmpty()) return;
    QSaveFile file(path);
    const bool saved = file.open(QIODevice::WriteOnly) && file.write(QByteArray::fromStdString(cheats::writeCht(store.cheats()))) >= 0 && file.commit();
    message->setText(saved ? "Cheats exported." : "The cheats couldn't be exported: " + file.errorString());
}

// FBNeo

namespace {

/** The wheel scrolls the list, instead of changing the cheat. */
class ValueBox : public QComboBox {
public:
    ValueBox() { setFocusPolicy(Qt::StrongFocus); }

protected:
    void wheelEvent(QWheelEvent* event) override { event->ignore(); }
};

} // namespace

FbneoCheatsDialog::FbneoCheatsDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle("Cheats");
    resize(640, 600);
    search = searchLine();
    tree = cheatTree(2);
    tree->setSelectionMode(QAbstractItemView::NoSelection);
    tree->header()->setStretchLastSection(false);
    tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    tree->header()->setSectionResizeMode(1, QHeaderView::Fixed);
    tree->header()->resizeSection(1, 230);
    message = new QLabel("Looking for cheats...");
    message->setWordWrap(true);
    message->setObjectName("cheatsMessage");
    auto* bottom = new QHBoxLayout;
    bottom->addWidget(message, 1);
    bottom->addWidget(closeButton(this));
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(warning());
    layout->addWidget(search);
    layout->addWidget(tree, 1);
    layout->addLayout(bottom);
    connect(search, &QLineEdit::textChanged, this, &FbneoCheatsDialog::filter);
    connect(tree, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem* item) {
        const auto values = item->data(0, NUMBER_ROLE + 1).toStringList();
        if (values.size() == 2) emit changed(item->data(0, NUMBER_ROLE).toString(), values[item->checkState(0) == Qt::Checked ? 1 : 0]);
    });
}

void FbneoCheatsDialog::filter() {
    for (int i = 0; i < tree->topLevelItemCount(); i++) {
        tree->topLevelItem(i)->setHidden(!tree->topLevelItem(i)->text(0).contains(search->text().trimmed(), Qt::CaseInsensitive));
    }
}

void FbneoCheatsDialog::show(const std::vector<cheats::fbneo::Variable>& variables,
                             const std::vector<lemuroid::catalog::CoreVariable>& values) {
    const QSignalBlocker quiet(tree);
    tree->clear();
    const auto options = cheats::fbneo::parseOptions(variables);
    for (const auto& option : options) {
        auto current = option.values.front();
        for (const auto& value : values) {
            if (value.key == option.key && std::ranges::count(option.values, value.value) > 0) current = value.value;
        }
        const auto key = QString::fromStdString(option.key);
        auto* item = new QTreeWidgetItem(tree, {QString::fromStdString(option.name)});
        item->setToolTip(0, item->text(0));
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        // Off or on: a box to tick. More values: a list.
        if (option.values.size() == 2) {
            item->setData(0, NUMBER_ROLE, key);
            item->setData(0, NUMBER_ROLE + 1, QStringList {QString::fromStdString(option.values[0]), QString::fromStdString(option.values[1])});
            item->setCheckState(0, current == option.values[1] ? Qt::Checked : Qt::Unchecked);
        } else {
            auto* box = new ValueBox;
            for (const auto& value : option.values) box->addItem(QString::fromStdString(cheats::fbneo::label(value)), QString::fromStdString(value));
            box->setCurrentIndex(std::max(0, box->findData(QString::fromStdString(current))));
            connect(box, &QComboBox::activated, this, [this, box, key] { emit changed(key, box->currentData().toString()); });
            tree->setItemWidget(item, 1, box);
        }
    }
    filter();
    message->setText(options.empty() ? "FBNeo has no cheats for this game, or they couldn't be downloaded when it started." : "");
}

} // namespace app
