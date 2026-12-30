// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "aboutdialog.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QToolButton>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

#include "texts.h"
#include "theme.h"
#include "translate.h"
#include "updates.h"

namespace app {

namespace {

constexpr int URL_ROLE = Qt::UserRole;

QString resource(const QString& name) {
    QFile file(name);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
}

QLabel* paragraph(const QString& text) {
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    label->setOpenExternalLinks(true);
    return label;
}

/** A window with something to read. */
void showWindow(QWidget* parent, const QString& title, QWidget* content, QSize size, const QString& above = {}) {
    QDialog dialog(parent);
    dialog.setWindowTitle(title);
    auto* layout = new QVBoxLayout(&dialog);
    if (!above.isEmpty()) layout->addWidget(paragraph(above));
    layout->addWidget(content, 1);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::close);
    layout->addWidget(buttons);
    dialog.resize(size);
    dialog.exec();
}

/** A list in sections, all of them open. */
QTreeWidget* sectionList(const QStringList& columns) {
    auto* tree = new QTreeWidget;
    tree->setHeaderLabels(columns);
    tree->setRootIsDecorated(false);
    tree->setItemsExpandable(false);
    tree->setIndentation(0);
    tree->setAlternatingRowColors(false);
    tree->setFrameShape(QFrame::NoFrame);
    return tree;
}

QTreeWidgetItem* addSection(QTreeWidget* tree, const QString& name) {
    auto* section = new QTreeWidgetItem(tree, {name});
    auto font = tree->font();
    font.setBold(true);
    section->setFont(0, font);
    section->setFlags(Qt::ItemIsEnabled);
    section->setFirstColumnSpanned(true);
    section->setExpanded(true);
    section->setSizeHint(1, {0, tree->fontMetrics().height() + 20});
    return section;
}

} // namespace

AboutPage::AboutPage() {
    constexpr int ICON = 250, EDGE = 8, MOST_TEXT = 460;
    auto* picture = new QLabel;
    const auto ratio = devicePixelRatioF();
    auto raccoon = QPixmap(":/app.png").scaled(QSize(ICON, ICON) * ratio, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    raccoon.setDevicePixelRatio(ratio);
    picture->setPixmap(raccoon);

    auto* beside = new QWidget;
    auto* texts = new QVBoxLayout(beside);
    texts->setContentsMargins(0, 0, 0, 0);
    texts->setSpacing(4);
    int wide = 0;
    const auto line = [&](const QString& text, bool quiet, double grow = 1) {
        auto* label = paragraph(text);
        auto font = label->font();
        font.setPointSizeF(font.pointSizeF() * grow);
        font.setBold(grow > 1);
        label->setFont(font);
        // By itself, a name in Latin letters is on the left in Arabic too.
        if (isRightToLeft()) label->setAlignment(Qt::AlignRight | Qt::AlignAbsolute | Qt::AlignVCenter);
        if (quiet) label->setForegroundRole(QPalette::PlaceholderText);
        for (const auto& each : text.split('\n')) wide = std::max(wide, QFontMetrics(font).horizontalAdvance(each));
        texts->addWidget(label);
    };
    line("NeoBandit", false, 2.2);
    line(tl("Version %1").arg(APP_VERSION), true);
    line(text("about_developer").arg("DCXZero"), true);
    texts->addSpacing(10);
    line(text("about_description"), false);
    texts->addSpacing(10);
    line(text("about_features"), true);
    // As wide as its texts, for all of it to be in the middle.
    beside->setFixedWidth(std::min(wide + 4, MOST_TEXT));

    auto* top = new QHBoxLayout;
    top->setSpacing(36);
    top->addStretch();
    top->addWidget(picture);
    top->addWidget(beside, 0, Qt::AlignVCenter);
    top->addStretch();

    auto* bottom = new QHBoxLayout;
    bottom->setSpacing(10);
    const auto button = [&](const QString& iconName, const QString& text, auto does) {
        auto* made = new QPushButton(text);
        made->setIcon(icon(iconName));
        made->setAutoDefault(false);
        connect(made, &QPushButton::clicked, this, does);
        bottom->addWidget(made, 1);
    };
    button("website", text("about_website"), [] { QDesktopServices::openUrl(QUrl(WEBSITE)); });
    button("credits", tl("Credits"), [this] { showCredits(); });
    button("license", tl("Licenses"), [this] { showLicenses(); });

    auto* disclaimer = paragraph(text("about_disclaimer"));
    disclaimer->setForegroundRole(QPalette::PlaceholderText);
    disclaimer->setAlignment(Qt::AlignCenter);
    auto font = disclaimer->font();
    font.setPointSizeF(font.pointSizeF() * 0.9);
    disclaimer->setFont(font);

    auto* all = new QWidget;
    auto* layout = new QVBoxLayout(all);
    layout->setContentsMargins(EDGE, EDGE, EDGE, 0);
    layout->setSpacing(12);
    layout->addLayout(top, 1);
    layout->addLayout(bottom);
    layout->addWidget(disclaimer);
    add(all);
}

void AboutPage::paintEvent(QPaintEvent* event) {
    Card::paintEvent(event);
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    // Inside the card's line.
    const auto place = QRectF(rect()).adjusted(1, 1, -1, -1);
    const auto wanted = (place.size() * devicePixelRatioF()).toSize();
    if (art.size() != wanted || isDark != dark) {
        const auto scaled = QImage(dark ? ":/about/window-dark.png" : ":/about/window-light.png").scaled(wanted, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        art = QPixmap::fromImage(scaled.copy(QRect({(scaled.width() - wanted.width()) / 2, (scaled.height() - wanted.height()) / 2}, wanted)));
        isDark = dark;
    }
    QPainter painter(this);
    QPainterPath shape;
    shape.addRoundedRect(place, 9, 9);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setClipPath(shape);
    painter.drawPixmap(place, art, art.rect());
}

void AboutPage::showLicenses() {
    auto* tabs = new QTabWidget;
    const auto add = [&](const QString& name, const QString& file) {
        auto* shown = new QPlainTextEdit(resource(file));
        shown->setReadOnly(true);
        shown->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        tabs->addTab(shown, name);
    };
    add("NeoBandit", ":/data/COPYING");
    add(tl("Third-party licenses"), othersLicenses());
    showWindow(this, tl("Licenses"), tabs, {860, 640});
}

void AboutPage::showCredits() {
    auto* tree = sectionList({tl("Project"), tl("By"), tl("Used for"), tl("License")});
    QTreeWidgetItem* section = nullptr;
    // "# Section", or: project, authors, use, licence and page, with tabs between them.
    for (const auto& line : resource(":/data/credits.tsv").split('\n', Qt::SkipEmptyParts)) {
        if (line.startsWith("# ")) {
            section = addSection(tree, line.mid(2));
            continue;
        }
        const auto fields = line.split('\t');
        if (section == nullptr || fields.size() != 5) continue;
        auto* item = new QTreeWidgetItem(section, fields.mid(0, 4));
        item->setForeground(0, tree->palette().link());
        item->setData(0, URL_ROLE, fields[4]);
        for (int column = 0; column < 4; column++) item->setToolTip(column, column == 0 ? fields[4] : fields[column]);
        item->setSizeHint(1, {0, tree->fontMetrics().height() + 10});
    }
    tree->expandAll();
    tree->header()->setStretchLastSection(false);
    for (const int column : {0, 3}) tree->header()->setSectionResizeMode(column, QHeaderView::ResizeToContents);
    for (const int column : {1, 2}) tree->header()->setSectionResizeMode(column, QHeaderView::Stretch);
    const auto open = [](QTreeWidgetItem* item) {
        if (const auto url = item->data(0, URL_ROLE).toString(); !url.isEmpty()) QDesktopServices::openUrl(QUrl(url));
    };
    connect(tree, &QTreeWidget::itemClicked, tree, [open](QTreeWidgetItem* item, int column) { if (column == 0) open(item); });
    showWindow(this, tl("Credits"), tree, {900, 640}, tl("Thank you to everyone behind these projects. NeoBandit wouldn't exist without them."));
}

QString othersLicenses() { return QCoreApplication::applicationDirPath() + "/THIRD-PARTY-LICENSES.txt"; }

void showSystems(QWidget* parent, const DataFolder& data) {
    auto* tree = sectionList({tl("System"), tl("Core"), {}});
    tree->setSelectionMode(QAbstractItemView::NoSelection);
    tree->setFocusPolicy(Qt::NoFocus);
    tree->setIconSize({22, 22});
    for (const auto& maker : systemsByMaker()) {
        auto* section = addSection(tree, tl(maker.name));
        bool second = false;
        for (const auto* system : maker.systems) {
            auto* item = new QTreeWidgetItem(section, {fullSystemName(*system), coreTitle(*system)});
            item->setIcon(0, QIcon(":/systems/" + systemGroup(*system) + ".png"));
            // Not on the core's column, which is as wide as its texts.
            item->setSizeHint(0, {0, tree->fontMetrics().height() + 14});
            if (second) for (int column = 0; column < 3; column++) item->setBackground(column, tree->palette().alternateBase());
            second = !second;
            auto* folder = new QToolButton;
            folder->setIcon(icon("load"));
            folder->setIconSize({18, 18});
            const auto path = data.roms(*system);
            folder->setToolTip(tl("Open its games folder:") + '\n' + QDir::toNativeSeparators(QString::fromStdString(path)));
            QObject::connect(folder, &QToolButton::clicked, tree, [path = QString::fromStdString(path)] {
                QDir().mkpath(path);
                QDesktopServices::openUrl(QUrl::fromLocalFile(path));
            });
            tree->setItemWidget(item, 2, folder);
        }
    }
    tree->expandAll();
    tree->header()->setStretchLastSection(false);
    tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (const int column : {1, 2}) tree->header()->setSectionResizeMode(column, QHeaderView::ResizeToContents);
    showWindow(parent, tl("Emulated systems"), tree, {640, 620}, tl("Every system NeoBandit plays, and the core that emulates it."));
}

} // namespace app
