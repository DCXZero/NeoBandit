// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "messages.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>

#include <algorithm>
#include <vector>

namespace app {

namespace {

QPixmap warningIcon(const QColor& color, int size, double ratio) {
    auto image = QImage(":/icons/warning.png").scaled(QSize(size, size) * ratio, Qt::KeepAspectRatio, Qt::SmoothTransformation)
            .convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QPainter painter(&image);
    painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
    painter.fillRect(image.rect(), color);
    painter.end();
    auto result = QPixmap::fromImage(std::move(image));
    result.setDevicePixelRatio(ratio);
    return result;
}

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
    // Android's colours.
    const bool dark = box->palette().color(QPalette::Window).lightness() < 128;
    const QString content = dark ? "#ffe3e6" : "#3b0906";
    box->setStyleSheet(QString("QFrame#warning { background: %1; border-radius: 8px; } QFrame#warning QLabel { color: %2; }").arg(dark ? "#680a16" : "#ef9a92", content));
    auto* picture = new QLabel;
    picture->setPixmap(warningIcon(QColor(content), 20, box->devicePixelRatioF()));
    auto* label = new QLabel(text);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    auto* layout = new QHBoxLayout(box);
    layout->setContentsMargins(10, 8, 10, 8);
    layout->setSpacing(10);
    layout->addWidget(picture, 0, Qt::AlignTop);
    layout->addWidget(label, 1);
    return box;
}

void warn(QWidget* parent, const QString& text) {
    QMessageBox box(QMessageBox::NoIcon, "Lemuroid-S", text, QMessageBox::Ok, parent);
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
