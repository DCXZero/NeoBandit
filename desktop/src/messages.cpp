// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "messages.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>

#include <algorithm>
#include <vector>

#include "theme.h"

namespace app {

namespace {

/** The triangle of a warning's box, in the theme's colour of the moment. */
class WarningIcon : public QWidget {
public:
    WarningIcon() { setFixedSize(SIZE, SIZE); }

protected:
    void paintEvent(QPaintEvent*) override {
        const auto ratio = devicePixelRatioF();
        auto picture = tinted(QImage(":/icons/warning.png").scaled((QSizeF(SIZE, SIZE) * ratio).toSize(), Qt::KeepAspectRatio, Qt::SmoothTransformation), QColor::fromRgb(warningColors().icon));
        picture.setDevicePixelRatio(ratio);
        QPainter(this).drawImage(0, 0, picture);
    }

private:
    static constexpr int SIZE = 20;
};

void dress(QMessageBox& box) {
    box.setTextFormat(Qt::PlainText);
    const auto ratio = box.devicePixelRatioF();
    auto picture = QPixmap(":/icons/caution.png").scaled(QSize(44, 44) * ratio, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    picture.setDevicePixelRatio(ratio);
    box.setIconPixmap(picture);
    // In the middle of the text's height, and as far from it as from the window's edge: Qt puts it higher and to the left.
    auto* label = box.findChild<QLabel*>("qt_msgboxex_icon_label");
    auto* grid = qobject_cast<QGridLayout*>(box.layout());
    if (label == nullptr || grid == nullptr) return;
    label->setContentsMargins(10, 0, 0, 0);
    grid->setAlignment(label, Qt::AlignCenter);
    // What the buttons or the title make it wider goes to the text.
    if (auto* text = box.findChild<QLabel*>("qt_msgbox_label")) {
        int row = 0, column = 0, rows = 0, columns = 0;
        grid->getItemPosition(grid->indexOf(text), &row, &column, &rows, &columns);
        grid->setColumnStretch(column, 1);
    }
}

} // namespace

QFrame* warningBox(const QString& text) {
    auto* box = new QFrame;
    box->setObjectName("warning");
    auto* label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    auto* layout = new QHBoxLayout(box);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(10);
    layout->addWidget(new WarningIcon, 0, Qt::AlignTop);
    layout->addWidget(label, 1);
    return box;
}

void warn(QWidget* parent, const QString& text) {
    QMessageBox box(QMessageBox::NoIcon, "NeoBandit", text, QMessageBox::Ok, parent);
    dress(box);
    box.exec();
}

int choose(QWidget* parent, const QString& title, const QString& text, const QStringList& actions, const QString& none) {
    QMessageBox box(QMessageBox::NoIcon, title, text, QMessageBox::NoButton, parent);
    dress(box);
    std::vector<QAbstractButton*> buttons;
    for (const auto& action : actions) buttons.push_back(box.addButton(action, QMessageBox::AcceptRole));
    auto* neither = box.addButton(none, QMessageBox::RejectRole);
    box.setEscapeButton(neither);
    box.setDefaultButton(neither);
    box.exec();
    const auto clicked = std::ranges::find(buttons, box.clickedButton());
    return clicked == buttons.end() ? -1 : int(clicked - buttons.begin());
}

bool confirm(QWidget* parent, const QString& title, const QString& text, const QString& action, const QString& warning) {
    QMessageBox box(QMessageBox::NoIcon, title, text, QMessageBox::Cancel, parent);
    dress(box);
    // Under the text, in the place of Qt's second one.
    if (auto* grid = qobject_cast<QGridLayout*>(box.layout()); grid != nullptr && !warning.isEmpty()) grid->addWidget(warningBox(warning), 1, grid->columnCount() - 1);
    auto* yes = box.addButton(action, QMessageBox::AcceptRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.exec();
    return box.clickedButton() == yes;
}

} // namespace app
