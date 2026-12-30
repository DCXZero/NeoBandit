// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <QComboBox>
#include <QFrame>

#include <vector>

class QAbstractScrollArea;
class QLabel;
class QVBoxLayout;

namespace app {

/** Settings that go together, under a title: their names on the left and what changes them on the right. */
class Card : public QFrame {
public:
    explicit Card(const QString& title = {});

    void row(const QString& name, QWidget* control);
    /** With a button that does it, and what that is under its name. */
    void row(const QString& name, const QString& description, QWidget* button);
    /** Makes the controls of every card in it as wide as the one that needs the most, within the limits of a row. */
    static void evenOut(const QWidget& all);
    void add(QWidget* widget);
    /** The name of a part of it. */
    void heading(const QString& name);
    /** Buttons next to one another. */
    void buttons(const std::vector<QWidget*>& all);
    /** Greyed, below what it's about. */
    void note(const QString& text);

private:
    QVBoxLayout* rows;
};

/** A drop-down list in a scrolling page: the wheel scrolls the page, instead of changing the choice. A choice too long for it is shortened. */
class ChoiceBox : public QComboBox {
public:
    explicit ChoiceBox(QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
};

QLabel* noteLabel(const QString& text);

/** Fingers move what's in it. */
void scrollByTouch(QAbstractScrollArea* area);

/** [content] with a scroll bar when it doesn't fit. */
QWidget* scrolling(QWidget* content);

} // namespace app
