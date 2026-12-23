// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "card.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QVBoxLayout>

namespace app {

namespace {

constexpr int CONTROL = 210;

} // namespace

Card::Card(const QString& title) : rows(new QVBoxLayout(this)) {
    setObjectName("section");
    rows->setContentsMargins(16, 12, 16, 14);
    rows->setSpacing(9);
    if (title.isEmpty()) return;
    auto* label = new QLabel("<b>" + title.toHtmlEscaped() + "</b>");
    rows->addWidget(label);
}

void Card::row(const QString& name, QWidget* control) {
    auto* line = new QHBoxLayout;
    auto* label = new QLabel(name);
    label->setBuddy(control);
    control->setFixedWidth(CONTROL);
    line->addWidget(label, 1);
    line->addWidget(control);
    rows->addLayout(line);
}

void Card::add(QWidget* widget) { rows->addWidget(widget); }

void Card::buttons(const std::vector<QWidget*>& all) {
    auto* line = new QHBoxLayout;
    for (auto* button : all) line->addWidget(button);
    line->addStretch();
    rows->addLayout(line);
}

void Card::note(const QString& text) { rows->addWidget(noteLabel(text)); }

QLabel* noteLabel(const QString& text) {
    auto* label = new QLabel(text);
    label->setWordWrap(true);
    label->setForegroundRole(QPalette::PlaceholderText);
    return label;
}

QHBoxLayout* columns(const std::vector<std::vector<QWidget*>>& all) {
    auto* result = new QHBoxLayout;
    result->setSpacing(12);
    for (const auto& cards : all) {
        auto* column = new QVBoxLayout;
        column->setSpacing(12);
        for (auto* card : cards) column->addWidget(card);
        column->addStretch();
        result->addLayout(column, 1);
    }
    return result;
}

QWidget* scrolling(QWidget* content) {
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(content);
    return scroll;
}

} // namespace app
