// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QFrame>

#include <vector>

class QHBoxLayout;
class QLabel;
class QVBoxLayout;

namespace app {

/** Settings that go together, under a title: their names on the left and what changes them on the right. */
class Card : public QFrame {
public:
    explicit Card(const QString& title = {});

    /** [control]: as wide as every other one. */
    void row(const QString& name, QWidget* control);
    void add(QWidget* widget);
    /** Buttons next to one another. */
    void buttons(const std::vector<QWidget*>& all);
    /** Greyed, below what it's about. */
    void note(const QString& text);

private:
    QVBoxLayout* rows;
};

QLabel* noteLabel(const QString& text);

/** Side by side, each of them as tall as what's in it. */
QHBoxLayout* columns(const std::vector<std::vector<QWidget*>>& all);

/** [content] with a scroll bar when it doesn't fit. */
QWidget* scrolling(QWidget* content);

} // namespace app
