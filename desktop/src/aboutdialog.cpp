// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "aboutdialog.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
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
#include <QSysInfo>
#include <QTabWidget>
#include <QToolButton>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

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
    auto* picture = new QLabel;
    const QPixmap raccoon(":/app.png");
    const auto ratio = devicePixelRatioF();
    auto scaled = raccoon.scaled(QSize(210, 210) * ratio, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    scaled.setDevicePixelRatio(ratio);
    picture->setPixmap(scaled);

    auto* name = new QLabel("NeoBandit");
    auto font = name->font();
    font.setPointSizeF(font.pointSizeF() * 2);
    font.setBold(true);
    name->setFont(font);
    // By itself, a name in Latin letters is on the left in Arabic too.
    if (isRightToLeft()) name->setAlignment(Qt::AlignRight | Qt::AlignAbsolute | Qt::AlignVCenter);
    auto* versionText = new QLabel(versionLine());
    versionText->setForegroundRole(QPalette::PlaceholderText);
    auto* copy = new QToolButton;
    copy->setIcon(icon("copy"));
    copy->setToolTip(tl("Copy version info"));
    connect(copy, &QToolButton::clicked, this, [] { QApplication::clipboard()->setText(versionReport()); });
    auto* versionRow = new QHBoxLayout;
    versionRow->addWidget(versionText);
    versionRow->addWidget(copy);
    versionRow->addStretch();

    auto* texts = new QVBoxLayout;
    texts->setSpacing(10);
    texts->addStretch();
    texts->addWidget(name);
    texts->addLayout(versionRow);
    texts->addWidget(paragraph(text("about_description")));
    texts->addWidget(paragraph(text("about_features")));
    auto* disclaimer = paragraph(text("about_disclaimer"));
    disclaimer->setForegroundRole(QPalette::PlaceholderText);
    texts->addWidget(disclaimer);
    texts->addStretch();

    auto* top = new QHBoxLayout;
    top->setSpacing(28);
    top->addWidget(picture, 0, Qt::AlignCenter);
    top->addLayout(texts, 1);
    // Away from the lines of the art.
    top->addSpacing(28);

    bottom = new QHBoxLayout;
    const auto button = [&](const QString& iconName, const QString& text, auto does) {
        auto* made = new QPushButton(text);
        made->setIcon(icon(iconName));
        made->setAutoDefault(false);
        connect(made, &QPushButton::clicked, this, does);
        bottom->addWidget(made);
    };
    button("website", text("about_website"), [] { QDesktopServices::openUrl(QUrl(WEBSITE)); });
    button("source", "GitHub", [] { QDesktopServices::openUrl(QUrl(PROJECT_PAGE)); });
    button("credits", tl("Credits"), [this] { showCredits(); });
    button("license", tl("License"), [this] { showLicense(); });
    bottom->addStretch();

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(20);
    layout->addLayout(top, 1);
    layout->addLayout(bottom);
}

void AboutPage::addButton(QWidget* button) { bottom->addWidget(button); }

AboutDialog::AboutDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tl("About NeoBandit"));
    auto* page = new AboutPage;
    auto* closeButton = new QPushButton(tl("Close"));
    connect(closeButton, &QPushButton::clicked, this, &QDialog::close);
    page->addButton(closeButton);
    closeButton->setDefault(true);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 24, 24, 18);
    layout->addWidget(page);
    setMinimumSize(660, 390);
    resize(minimumSize());
}

void AboutArt::paint(QWidget& widget, qreal round) {
    const bool dark = widget.palette().color(QPalette::Window).lightness() < 128;
    const auto size = (QSizeF(widget.size()) * widget.devicePixelRatioF()).toSize();
    if (picture.size() != size || isDark != dark) {
        const auto scaled = QImage(dark ? ":/about/window-dark.png" : ":/about/window-light.png").scaled(size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        picture = QPixmap::fromImage(scaled.copy(QRect({(scaled.width() - size.width()) / 2, (scaled.height() - size.height()) / 2}, size)));
        isDark = dark;
    }
    QPainter painter(&widget);
    if (round > 0) {
        QPainterPath shape;
        shape.addRoundedRect(widget.rect(), round, round);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setClipPath(shape);
    }
    painter.drawPixmap(widget.rect(), picture);
}

void AboutDialog::paintEvent(QPaintEvent*) { art.paint(*this); }

AboutCard::AboutCard() { add(new AboutPage); }

void AboutCard::paintEvent(QPaintEvent* event) {
    Card::paintEvent(event);
    art.paint(*this, 10);
}

void AboutPage::showLicense() {
    auto* tabs = new QTabWidget;
    const auto add = [&](const QString& name, const QString& file) {
        auto* shown = new QPlainTextEdit(resource(file));
        shown->setReadOnly(true);
        shown->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        tabs->addTab(shown, name);
    };
    add("NeoBandit", ":/data/COPYING");
    add(tl("Third-party licenses"), othersLicenses());
    showWindow(this, tl("License"), tabs, {860, 640});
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

QString versionLine() { return tl("Version %1 (test version)").arg(APP_VERSION) + " · " + text("about_developer").replace("%1$s", "DCXZero"); }
QString versionReport() { return "NeoBandit, " + tl("Version %1 (test version)").arg(APP_VERSION) + ", " + QSysInfo::prettyProductName() + ", Qt " + qVersion(); }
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
