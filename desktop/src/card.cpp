// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "card.h"

#include <algorithm>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QScroller>
#include <QScrollerProperties>
#include <QStyleOptionComboBox>
#include <QStylePainter>
#include <QVBoxLayout>
#include <QWheelEvent>

namespace app {

namespace {

constexpr int CONTROL = 210, MOST_CONTROL = 320;
constexpr const char* IS_CONTROL = "cardControl";

} // namespace

Card::Card(const QString& title) : rows(new QVBoxLayout(this)) {
    setObjectName("section");
    rows->setContentsMargins(16, 12, 16, 14);
    rows->setSpacing(9);
    if (title.isEmpty()) return;
    heading(title);
}

void Card::row(const QString& name, QWidget* control) {
    auto* line = new QHBoxLayout;
    auto* label = new QLabel(name);
    label->setBuddy(control);
    control->setFixedWidth(CONTROL);
    control->setProperty(IS_CONTROL, true);
    line->addWidget(label, 1);
    line->addWidget(control);
    rows->addLayout(line);
}

void Card::row(const QString& name, const QString& description, QWidget* button) {
    auto* texts = new QVBoxLayout;
    texts->setSpacing(1);
    texts->addWidget(new QLabel(name));
    texts->addWidget(noteLabel(description));
    auto* line = new QHBoxLayout;
    line->setSpacing(16);
    line->addLayout(texts, 1);
    button->setAccessibleName(name);
    line->addWidget(button);
    rows->addLayout(line);
}

void Card::evenOut(const QWidget& all) {
    QList<QWidget*> controls;
    int wide = CONTROL;
    for (auto* each : all.findChildren<QWidget*>()) {
        if (!each->property(IS_CONTROL).toBool()) continue;
        controls << each;
        wide = std::max(wide, each->sizeHint().width());
    }
    for (auto* each : controls) each->setFixedWidth(std::min(wide, MOST_CONTROL));
}

void Card::heading(const QString& name) {
    auto* label = new QLabel("<b>" + name.toHtmlEscaped() + "</b>");
    // By itself, a name in Latin letters is on the left in Arabic too.
    if (QGuiApplication::isRightToLeft()) label->setAlignment(Qt::AlignRight | Qt::AlignAbsolute | Qt::AlignVCenter);
    // The accent colour, as on Android.
    label->setForegroundRole(QPalette::BrightText);
    rows->addWidget(label);
}

void Card::add(QWidget* widget) { rows->addWidget(widget); }

void Card::buttons(const std::vector<QWidget*>& all) {
    auto* line = new QHBoxLayout;
    for (auto* button : all) line->addWidget(button);
    line->addStretch();
    rows->addLayout(line);
}

void Card::note(const QString& text) { rows->addWidget(noteLabel(text)); }

ChoiceBox::ChoiceBox(QWidget* parent) : QComboBox(parent) {
    setFocusPolicy(Qt::StrongFocus);
    setSizeAdjustPolicy(AdjustToContents);
}

void ChoiceBox::paintEvent(QPaintEvent*) {
    QStylePainter painter(this);
    QStyleOptionComboBox option;
    initStyleOption(&option);
    painter.drawComplexControl(QStyle::CC_ComboBox, option);
    int room = style()->subControlRect(QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxEditField, this).width();
    if (!option.currentIcon.isNull()) room -= option.iconSize.width() + 4;
    option.currentText = option.fontMetrics.elidedText(option.currentText, Qt::ElideRight, room);
    painter.drawControl(QStyle::CE_ComboBoxLabel, option);
}

void ChoiceBox::wheelEvent(QWheelEvent* event) { event->ignore(); }

QLabel* noteLabel(const QString& text) {
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    label->setForegroundRole(QPalette::PlaceholderText);
    return label;
}

void scrollByTouch(QAbstractScrollArea* area) {
    QScroller::grabGesture(area->viewport(), QScroller::TouchGesture);
    auto* scroller = QScroller::scroller(area->viewport());
    auto how = scroller->scrollerProperties();
    // It holds the presses back to see whether they move, and then a double tap isn't one.
    how.setScrollMetric(QScrollerProperties::MousePressEventDelay, 0);
    // The list stops at its ends, as with the mouse.
    for (const auto metric : {QScrollerProperties::HorizontalOvershootPolicy, QScrollerProperties::VerticalOvershootPolicy}) {
        how.setScrollMetric(metric, QVariant::fromValue(QScrollerProperties::OvershootAlwaysOff));
    }
    scroller->setScrollerProperties(how);
}

QWidget* scrolling(QWidget* content) {
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(content);
    scrollByTouch(scroll);
    return scroll;
}

} // namespace app
