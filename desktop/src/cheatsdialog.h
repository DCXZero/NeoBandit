// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QDialog>

#include <vector>

#include "cheatstore.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

namespace app {

/** The running game's cheats: which are on, and the user's own. */
class CheatsDialog : public QDialog {
    Q_OBJECT

public:
    /** [on]: the cheats that are on, changed here. [gamePage]: this game's on GameHacking.org. */
    CheatsDialog(CheatStore& store, CheatList& on, const QString& gamePage, QWidget* parent);

signals:
    /** Others are on now. */
    void changed();

private:
    void show();
    void filter();
    void updateButtons();
    void toggled(QTreeWidgetItem* item);
    void menu(const QPoint& place);
    CheatList selected() const;
    void change(CheatList list);
    void add();
    void edit();
    void remove();
    void importFile();
    void exportFile();

    CheatStore& store;
    CheatList& on;
    QLineEdit* search;
    QTreeWidget* tree;
    QLabel* message;
    QPushButton *addButton, *editButton, *removeButton, *exportButton, *importButton, *restoreButton, *retryButton;
    bool ready = false;
};

/** FBNeo's cheats: the core's own options, each off or with one of its values. */
class FbneoCheatsDialog : public QDialog {
    Q_OBJECT

public:
    explicit FbneoCheatsDialog(QWidget* parent);

    void show(const std::vector<lemuroid::cheats::fbneo::Variable>& variables,
              const std::vector<lemuroid::catalog::CoreVariable>& values);

signals:
    void changed(const QString& key, const QString& value);

private:
    void filter();

    QLineEdit* search;
    QTreeWidget* tree;
    QLabel* message;
};

} // namespace app
