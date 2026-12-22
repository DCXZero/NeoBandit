// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <QWidget>

#include "covers.h"
#include "library.h"

class QLabel;
class QPushButton;

namespace app {

/** The chosen game: its art as big as it fits, and what's known of it. */
class DetailsPanel : public QWidget {
    Q_OBJECT

public:
    explicit DetailsPanel(Covers& covers, QWidget* parent = nullptr);

    /** Null: none is chosen. */
    void show(const Game* game);

signals:
    void play(const QString& path);
    void favorite(const QString& path, bool on);

private:
    QString path;
    bool isFavorite = false;
    QWidget* art;
    QWidget* texts;
    QLabel* title;
    QLabel* about;
    QPushButton* favoriteButton;
};

} // namespace app
