// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "detailspanel.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QVBoxLayout>

#include <optional>

#include "gamelist.h"
#include "texts.h"
#include "theme.h"
#include "translate.h"

namespace app {

namespace {

class Art : public QWidget {
public:
    explicit Art(Covers& covers) : covers(covers) { setMinimumHeight(120); }
    void show(const Game* now) {
        game = now != nullptr ? std::optional(*now) : std::nullopt;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        if (!game) return;
        const auto cover = covers.get(*game);
        QPainter painter(this);
        painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        if (cover.isNull()) {
            const QIcon icon(":/systems/" + systemGroup(*game->system) + ".png");
            const int side = std::min({width(), height(), 160});
            painter.setOpacity(0.5);
            icon.paint(&painter, QRect((width() - side) / 2, (height() - side) / 2, side, side));
            return;
        }
        QRect place({}, cover.size().scaled(size(), Qt::KeepAspectRatio));
        place.moveCenter(rect().center());
        QPainterPath shape;
        shape.addRoundedRect(place, 8, 8);
        painter.setClipPath(shape);
        painter.drawPixmap(place, cover);
    }

private:
    Covers& covers;
    /** Its own: the library's may go away. */
    std::optional<Game> game;
};

} // namespace

DetailsPanel::DetailsPanel(Covers& covers, QWidget* parent) : QWidget(parent), art(new Art(covers)), texts(new QWidget) {
    title = new QLabel;
    title->setWordWrap(true);
    title->setAlignment(Qt::AlignHCenter);
    title->setTextFormat(Qt::PlainText);
    auto font = title->font();
    font.setPointSizeF(font.pointSizeF() * 1.4);
    font.setBold(true);
    title->setFont(font);
    about = new QLabel;
    about->setWordWrap(true);
    about->setAlignment(Qt::AlignHCenter);
    about->setTextFormat(Qt::PlainText);
    about->setForegroundRole(QPalette::PlaceholderText);
    auto* playButton = new QPushButton(icon("play"), tl("Play"));
    connect(playButton, &QPushButton::clicked, this, [this] { emit play(path); });
    favoriteButton = new QPushButton(icon("favorite"), {});
    connect(favoriteButton, &QPushButton::clicked, this, [this] { emit favorite(path, !isFavorite); });
    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(playButton);
    buttons->addWidget(favoriteButton);
    buttons->addStretch();
    auto* below = new QVBoxLayout(texts);
    below->setContentsMargins(0, 0, 0, 0);
    below->setSpacing(10);
    below->addWidget(title);
    below->addWidget(about);
    below->addLayout(buttons);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(16);
    layout->addWidget(art, 1);
    layout->addWidget(texts);
    setMinimumWidth(240);
    show(nullptr);
}

void DetailsPanel::show(const Game* game) {
    static_cast<Art*>(art)->show(game);
    texts->setVisible(game != nullptr);
    if (game == nullptr) return;
    path = game->path;
    isFavorite = game->favorite;
    title->setText(game->title);
    QStringList lines {systemName(*game->system)};
    if (!game->developer.isEmpty()) lines << game->developer;
    lines << playedTexts(*game);
    about->setText(lines.join('\n'));
    favoriteButton->setText(isFavorite ? tl("Remove favorite") : tl("Favorite"));
}

} // namespace app
