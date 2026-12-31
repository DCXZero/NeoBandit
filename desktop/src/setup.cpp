// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "setup.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QCheckBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRegularExpression>
#include <QStyle>
#include <QSet>
#include <QVariantAnimation>

#include <cmath>

#include "card.h"
#include "coversimport.h"
#include "texts.h"
#include "theme.h"
#include "translate.h"

namespace app {

SetupTexts setupTexts(SetupStep step, const Library& library) {
    switch (step) {
        case SetupStep::Theme: return {text("setup_theme_title"), text("setup_theme_message")};
        case SetupStep::Games: return {text("setup_games_title"), text("setup_games_message")};
        case SetupStep::Filter: return {text("setup_filter_title"), text("setup_filter_message")};
        case SetupStep::Saves: return {text("setup_saves_title"), text("setup_saves_message")};
        case SetupStep::Ready: break;
    }
    const auto count = library.games().size();
    if (count == 0) return {text("setup_ready_title"), library.scanning() ? tl("Looking for games...") : text("setup_ready_none")};
    QSet<QString> systems;
    for (const auto& game : library.games()) systems.insert(systemGroup(*game.system));
    return {text("setup_ready_title"), count == 1 ? tl("1 game") : systems.size() == 1 ? tl("%1 games").arg(count) : text("setup_ready_games").arg(count).arg(systems.size())};
}

const std::vector<SetupTheme>& setupThemes() {
    // Of the system's, only that it's neither.
    static const std::vector<SetupTheme> all = {{"system", tl("Follow system"), 0xff888888, 0xffaaaaaa, 0xffffffff}, {"light", text("theme_light"), 0xfff3f3f3, 0xffffffff, 0xff222222},
                                                {"dark", tl("Dark"), 0xff171717, 0xff303030, 0xffececec}, {"black", tl("OLED Black"), 0xff000000, 0xff1c1c1c, 0xffececec}};
    return all;
}

const std::vector<SetupFilter>& setupFilters() {
    // All but Smooth: next to HD mode there's little to see in a small picture, and six fill their rows.
    static const std::vector<SetupFilter> all = [] {
        std::vector<SetupFilter> made;
        for (const std::string id : {"hd", "sharp", "auto", "scale2x", "crt", "lcd"}) {
            // Its text says what's in the brackets.
            static const QRegularExpression brackets("\\s*[(\uFF08].*");
            made.push_back({QString::fromStdString(id), text("shader_filter_names_" + id).remove(brackets), text("setup_filter_" + id)});
        }
        return made;
    }();
    return all;
}

QString missingBiosText(const std::vector<NeededBios>& needed) {
    constexpr int MOST = 4;
    QStringList systems;
    for (const auto& one : needed) if (one.required && !systems.contains(one.system)) systems << one.system;
    if (systems.isEmpty()) return {};
    if (systems.size() > MOST) systems = systems.mid(0, MOST) << "…";
    return text("bios_needed_message").arg(systems.join(", "));
}

namespace {

constexpr int ROUND = 10;

/** A box with its edges on whole pixels, or in the accent's color all around when it's chosen. */
void paintChoice(QPainter& painter, const QAbstractButton& button) {
    const auto palette = button.palette();
    const bool chosen = button.isChecked();
    const qreal thick = chosen ? 2 : 1;
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(chosen || button.hasFocus() ? palette.color(QPalette::Accent) : palette.color(QPalette::Mid), thick));
    painter.setBrush(palette.color(button.underMouse() ? QPalette::Midlight : QPalette::Button));
    const auto place = QRectF(button.rect()).adjusted(thick / 2, thick / 2, -thick / 2, -thick / 2);
    painter.drawRoundedRect(place, ROUND, ROUND);
    if (!chosen || !button.hasFocus()) return;
    // Both: another line inside.
    painter.setPen(QPen(palette.color(QPalette::Text), 2));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(place.adjusted(2, 2, -2, -2), ROUND - 2, ROUND - 2);
}

/** A picture with its name under it, one of several. */
class PictureChoice : public QAbstractButton {
public:
    /** [picture]: its size, and all the rest [scale] times as large. */
    PictureChoice(const QString& name, QString about, QSizeF picture, qreal scale, const QFont& font)
            : about(std::move(about)), size((picture * scale).toSize()), scale(scale), EDGE(qRound(9 * scale)), LINE(qRound(24 * scale)) {
        setFont(font);
        setText(name);
        setCheckable(true);
        setAttribute(Qt::WA_Hover);
        setFocusPolicy(Qt::StrongFocus);
        setAccessibleDescription(this->about);
        setFixedSize(sizeHint());
    }
    QSize sizeHint() const override {
        return {size.width() + 2 * EDGE, size.height() + 2 * EDGE + LINE + (about.isEmpty() ? 0 : LINE - 2)};
    }

protected:
    virtual void paintPicture(QPainter& painter, const QRectF& place) = 0;
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        paintChoice(painter, *this);
        const QRectF place(EDGE, EDGE, size.width(), size.height());
        painter.save();
        QPainterPath shape;
        shape.addRoundedRect(place, 6 * scale, 6 * scale);
        painter.setClipPath(shape);
        paintPicture(painter, place);
        painter.restore();
        const auto write = [&](const QString& words, int top, const QColor& color) {
            painter.setPen(color);
            painter.drawText(QRect(EDGE, top, size.width(), LINE), Qt::AlignCenter, painter.fontMetrics().elidedText(words, Qt::ElideRight, size.width()));
        };
        auto font = this->font();
        font.setBold(true);
        painter.setFont(font);
        write(text(), size.height() + EDGE + qRound(5 * scale), palette().color(QPalette::Text));
        painter.setFont(this->font());
        if (!about.isEmpty()) write(about, size.height() + EDGE + LINE + qRound(3 * scale), palette().color(QPalette::PlaceholderText));
    }

private:
    const QString about;
    const QSize size;

protected:
    const qreal scale;

private:
    const int EDGE, LINE;
};

class ThemeChoice : public PictureChoice {
public:
    ThemeChoice(const SetupTheme& theme, qreal scale, const QFont& font) : PictureChoice(theme.name, {}, {152, 84}, scale, font), theme(theme) {}

protected:
    void paintPicture(QPainter& painter, const QRectF& place) override {
        painter.fillRect(place, QColor::fromRgb(theme.page));
        painter.setPen(Qt::NoPen);
        const auto box = [&](qreal x, qreal y, qreal w, qreal h, QRgb color) {
            painter.setBrush(QColor::fromRgb(color));
            painter.drawRoundedRect(QRectF(place.x() + x * scale, place.y() + y * scale, w * scale, h * scale), 3 * scale, 3 * scale);
        };
        box(12, 12, 72, 8, theme.text);
        for (int i = 0; i < 3; i++) box(12 + i * 44, 32, 40, 40, theme.panel);
    }

private:
    const SetupTheme theme;
};

class FilterChoice : public PictureChoice {
public:
    FilterChoice(const SetupFilter& filter, qreal scale, const QFont& font) : PictureChoice(filter.name, filter.about, {171.1, 110}, scale, font), picture(":/setup/" + filter.id + ".png") {}

protected:
    void paintPicture(QPainter& painter, const QRectF& place) override {
        const auto pixels = (place.size() * devicePixelRatioF()).toSize();
        if (scaled.size() != pixels) scaled = picture.scaled(pixels, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        painter.drawImage(place, scaled);
    }

private:
    const QImage picture;
    QImage scaled;
};

/** A theme color: only its circle, or with its name where the color doesn't say what it is. */
class ColorChoice : public QAbstractButton {
public:
    ColorChoice(const QString& name, const QColor& color, bool named, qreal scale, const QFont& font) : color(color), named(named), SIZE(qRound(36 * scale)), GAP(qRound(8 * scale)) {
        setFont(font);
        setText(name);
        setToolTip(named ? QString() : name);
        setCheckable(true);
        setAttribute(Qt::WA_Hover);
        setFocusPolicy(Qt::StrongFocus);
        setFixedSize(sizeHint());
    }
    QSize sizeHint() const override { return {SIZE + (named ? fontMetrics().horizontalAdvance(text()) + 2 * GAP : 0), SIZE}; }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const bool right = isRightToLeft();
        const QRectF place(right ? width() - SIZE : 0, 0, SIZE, SIZE);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        const qreal edge = SIZE * 0.14;
        painter.drawEllipse(place.adjusted(edge, edge, -edge, -edge));
        if (isChecked() || underMouse() || hasFocus()) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(palette().color(hasFocus() ? QPalette::Accent : isChecked() ? QPalette::Text : QPalette::Mid), 2));
            painter.drawEllipse(place.adjusted(1, 1, -1, -1));
            if (isChecked() && hasFocus()) {
                painter.setPen(QPen(palette().color(QPalette::Text), 2));
                painter.drawEllipse(place.adjusted(3, 3, -3, -3));
            }
        }
        if (!named) return;
        painter.setPen(palette().color(QPalette::Text));
        painter.drawText(rect().adjusted(right ? 0 : SIZE + GAP, 0, right ? -SIZE - GAP : 0, 0), Qt::AlignVCenter | Qt::AlignLeading, text());
    }

private:
    const QColor color;
    const bool named;
    const int SIZE, GAP;
};

/** How far it is. */
class Dots : public QWidget {
public:
    int now = 0;
    void setScale(qreal scale) {
        DOT = qRound(8 * scale), GAP = qRound(7 * scale), LONG = qRound(24 * scale);
        setFixedSize((SETUP_STEPS - 1) * (DOT + GAP) + LONG, DOT);
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        int x = 0;
        for (int i = 0; i < SETUP_STEPS; i++) {
            const int wide = i == now ? LONG : DOT;
            painter.setBrush(palette().color(i == now ? QPalette::Highlight : QPalette::Mid));
            painter.drawRoundedRect(QRect(isRightToLeft() ? width() - x - wide : x, 0, wide, DOT), DOT / 2.0, DOT / 2.0);
            x += wide + GAP;
        }
    }

private:
    int DOT = 0, GAP = 0, LONG = 0;
};

/** A picture that goes aside while it fades, and another one that comes after it the same way. */
class Slide : public QWidget {
public:
    Slide(QPixmap before, QPixmap after, qreal way, QWidget* parent) : QWidget(parent), before(std::move(before)), after(std::move(after)), way(way) { resize(parent->size()); }
    /** 0 to 2: the first one's and the second one's. */
    void setPart(qreal now) {
        part = now;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        const bool leaves = part < 1;
        const qreal away = leaves ? -part * part : (2 - part) * (2 - part);
        painter.setOpacity(1 - std::abs(away));
        painter.drawPixmap(QPointF(FAR * way * away, 0), leaves ? before : after);
    }

private:
    static constexpr int FAR = 40;
    const QPixmap before, after;
    const qreal way;
    qreal part = 0;
};

} // namespace

SetupPage::SetupPage(Settings& settings, const Library& library, bool again) : settings(settings), library(library), again(again) {
    page = new QWidget;
    picture = new QLabel;
    name = new QLabel("NeoBandit");
    top = new QHBoxLayout;
    top->addWidget(picture);
    top->addWidget(name);
    top->addStretch();

    title = new QLabel;
    about = new QLabel;
    about->setForegroundRole(QPalette::PlaceholderText);
    middle = new QVBoxLayout;
    middle->addStretch();
    for (auto* label : {title, about}) {
        label->setAlignment(Qt::AlignCenter);
        label->setWordWrap(true);
        middle->addWidget(label);
    }
    middle->addStretch();

    dots = new Dots;
    backButton = button(text("back"), false, [this] { back(); });
    nextButton = button({}, true, [this] { next(); });
    auto* bottom = new QHBoxLayout;
    // The dots stay in the middle.
    auto *before = new QHBoxLayout, *after = new QHBoxLayout;
    before->addWidget(backButton);
    before->addStretch();
    after->addStretch();
    after->addWidget(nextButton);
    bottom->addLayout(before, 1);
    bottom->addWidget(dots);
    bottom->addLayout(after, 1);

    auto* whole = new QVBoxLayout(this);
    whole->setContentsMargins(0, 0, 0, 0);
    whole->addWidget(page);
    layout = new QVBoxLayout(page);
    layout->addLayout(top);
    layout->addLayout(middle, 1);
    layout->addLayout(bottom);
    // It never makes the window larger.
    setMinimumSize(1, 1);
    whole->setSizeConstraint(QLayout::SetNoConstraint);
    show(SetupStep::Theme);
}

void SetupPage::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    fit();
}

void SetupPage::fit() {
    // In steps: not all of it is made again for each pixel that a window grows.
    const auto fits = std::clamp(std::floor(std::min(width() / 960.0, height() / 600.0) * 20) / 20, 0.6, 3.0);
    if (fits == scale) return;
    scale = fits;
    const auto font = [this](qreal size, bool bold) {
        auto made = QWidget::font();
        made.setPointSizeF(made.pointSizeF() * size * scale);
        made.setBold(bold);
        return made;
    };
    page->setFont(font(1, false));
    name->setFont(font(1.3, true));
    title->setFont(font(1.9, true));
    about->setFont(font(1, false));
    auto app = QPixmap(":/app.png").scaled(QSize(sized(40), sized(40)) * devicePixelRatioF(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    app.setDevicePixelRatio(devicePixelRatioF());
    picture->setPixmap(app);
    static_cast<Dots*>(dots)->setScale(scale);
    top->setSpacing(sized(10));
    middle->setSpacing(sized(10));
    layout->setContentsMargins(sized(28), sized(24), sized(28), sized(24));
    for (auto* each : {backButton, nextButton}) fitButton(*each);
    fill();
    // What had it may be gone, and Back would be the next one.
    if (moving == nullptr) focusFirst();
}

void SetupPage::fitButton(QPushButton& button) const {
    auto font = page->font();
    font.setBold(button.objectName() == "primary");
    button.setFont(font);
    button.setMinimumHeight(sized(38));
    button.setStyleSheet(QString("padding: %1px %2px; border-radius: %3px;").arg(sized(6)).arg(sized(14)).arg(sized(6)));
}

QPixmap SetupPage::pictured() {
    QPixmap picture(page->size() * devicePixelRatioF());
    picture.setDevicePixelRatio(devicePixelRatioF());
    picture.fill(Qt::transparent);
    page->render(&picture, {}, {}, QWidget::DrawChildren);
    return picture;
}

void SetupPage::slide(const QPixmap& before, bool forward) {
    constexpr int EACH = 130;
    auto* pictures = new Slide(before, pictured(), forward == isLeftToRight() ? 1 : -1, this);
    moving = pictures;
    page->hide();
    pictures->show();
    auto* time = new QVariantAnimation(pictures);
    time->setDuration(2 * EACH);
    time->setStartValue(0.0);
    time->setEndValue(2.0);
    connect(time, &QVariantAnimation::valueChanged, pictures, [pictures](const QVariant& now) { pictures->setPart(now.toReal()); });
    connect(time, &QVariantAnimation::finished, this, [this, pictures] {
        moving = nullptr;
        page->show();
        pictures->hide();
        pictures->deleteLater();
        focusFirst();
    });
    time->start();
}

void SetupPage::focusFirst() {
    first->setFocus();
}

QPushButton* SetupPage::button(const QString& name, bool primary, const std::function<void()>& does) {
    auto* made = new QPushButton(name);
    if (primary) made->setObjectName("primary");
    fitButton(*made);
    connect(made, &QPushButton::clicked, this, does);
    return made;
}

QWidget* SetupPage::row(const std::vector<QWidget*>& all, int space) {
    auto* made = new QWidget;
    auto* layout = new QHBoxLayout(made);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(sized(space));
    layout->addStretch();
    for (auto* each : all) layout->addWidget(each);
    layout->addStretch();
    return made;
}

void SetupPage::next() {
    if (moving != nullptr) return;
    if (step == SetupStep::Ready) emit finished(true);
    else show(SetupStep(int(step) + 1));
}

void SetupPage::back() {
    if (moving != nullptr) return;
    if (step != SetupStep::Theme) show(SetupStep(int(step) - 1));
    // Opened by the user, nothing is lost.
    else if (again) emit finished(false);
}

void SetupPage::setBios(const std::optional<std::vector<NeededBios>>& now) {
    needed = now;
    if (step != SetupStep::Ready) return;
    fill();
    if (moving == nullptr) focusFirst();
}

void SetupPage::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) return back();
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        // Held, it would go through one page after another.
        if (event->isAutoRepeat()) return;
        auto* button = qobject_cast<QAbstractButton*>(focusWidget());
        if (button == nullptr) button = first;
        // On the one that's chosen, or a switch, it's done with them.
        if (qobject_cast<QPushButton*>(button) == nullptr && (button->isChecked() || button->group() == nullptr)) button = nextButton;
        return button->click();
    }
    QWidget::keyPressEvent(event);
}

void SetupPage::show(SetupStep to) {
    const bool seen = isVisible(), forward = int(to) > int(step);
    const auto before = seen ? pictured() : QPixmap();
    step = to;
    static_cast<Dots*>(dots)->now = int(step);
    dots->update();
    backButton->setVisible(step != SetupStep::Theme || again);
    const bool asks = step == SetupStep::Games || step == SetupStep::Saves;
    nextButton->setText(step == SetupStep::Ready ? text("setup_start") : asks ? text("skip") : text("setup_next"));
    // What there is to do comes first.
    nextButton->setObjectName(asks ? "" : "primary");
    nextButton->style()->unpolish(nextButton);
    nextButton->style()->polish(nextButton);
    fitButton(*nextButton);
    nextButton->update();
    fill();
    if (seen) slide(before, forward);
    else if (first != nullptr) focusFirst();
}

void SetupPage::fill() {
    // Not before its size is known.
    if (scale == 0) return;
    const auto texts = setupTexts(step, library);
    title->setText(texts.title);
    about->setText(texts.text);
    if (content != nullptr) {
        middle->removeWidget(content);
        content->hide();
        content->deleteLater();
    }
    first = nextButton;
    switch (step) {
        case SetupStep::Theme: content = themes(); break;
        case SetupStep::Games:
            first = button(text("main_folder_lost_action"), true, [this] { emit chooseGames(); });
            content = row({first, button(text("home_roms_main_action"), false, [this] { next(); })}, 10);
            break;
        case SetupStep::Filter: content = filters(); break;
        case SetupStep::Saves: {
            const auto retroArch = retroArchFolder({"saves", "states"});
            std::vector<QWidget*> all;
            if (!retroArch.isEmpty()) all.push_back(button(text("setup_saves_retroarch"), true, [this, retroArch] { emit importSaves(retroArch); }));
            all.push_back(button(text("main_folder_lost_action"), all.empty(), [this] { emit importSaves({}); }));
            first = static_cast<QAbstractButton*>(all.front());
            content = row(all, 10);
            break;
        }
        case SetupStep::Ready: content = ready(); break;
    }
    content->setContentsMargins(0, sized(14), 0, 0);
    // Before the last stretch.
    middle->insertWidget(middle->count() - 1, content);
}

QWidget* SetupPage::themes() {
    auto* tint = new QCheckBox(tl("Background tint"));
    tint->setFont(page->font());
    tint->setStyleSheet(QString("QCheckBox { spacing: %1px; } QCheckBox::indicator { width: %2px; height: %2px; }").arg(sized(8)).arg(sized(16)));
    tint->setChecked(settings.backgroundTint());
    tint->setEnabled(settings.theme() != "black");
    connect(tint, &QCheckBox::toggled, this, [this](bool on) {
        settings.setBackgroundTint(on);
        emit themeChanged();
    });
    auto* cards = new QButtonGroup;
    std::vector<QWidget*> looks;
    for (const auto& theme : setupThemes()) {
        auto* card = new ThemeChoice(theme, scale, page->font());
        card->setChecked(theme.id == settings.theme());
        cards->addButton(card);
        looks.push_back(card);
        if (looks.size() == 1 || card->isChecked()) first = card;
        connect(card, &QAbstractButton::clicked, this, [this, tint, id = theme.id] {
            settings.setTheme(id);
            tint->setEnabled(id != "black");
            emit themeChanged();
        });
    }
    auto* colors = new QButtonGroup;
    const auto now = accentInUse(settings.accentColor());
    const auto color = [&](const QString& id, const QString& name, const QColor& sample, bool named) {
        auto* circle = new ColorChoice(name, sample, named, scale, page->font());
        circle->setChecked(id == now);
        colors->addButton(circle);
        connect(circle, &QAbstractButton::clicked, this, [this, id] {
            settings.setAccentColor(id);
            emit themeChanged();
        });
        return circle;
    };
    std::vector<QWidget*> all;
    for (const auto& [id, name, sample] : accentColors()) all.push_back(color(id, name, sample, false));
    const auto half = all.begin() + std::ptrdiff_t(all.size() / 2);
    auto* made = new QWidget;
    cards->setParent(made);
    colors->setParent(made);
    auto* layout = new QVBoxLayout(made);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(sized(6));
    layout->addWidget(row(looks, 12));
    layout->addSpacing(sized(14));
    layout->addWidget(row({all.begin(), half}, 8));
    layout->addWidget(row({half, all.end()}, 8));
    if (systemHasAccent()) layout->addWidget(row({color("system", tl("Follow system"), systemAccentSample(), true)}, 0));
    layout->addSpacing(sized(8));
    layout->addWidget(row({tint}, 0));
    return made;
}

QWidget* SetupPage::filters() {
    std::vector<QWidget*> all;
    auto* group = new QButtonGroup;
    for (const auto& filter : setupFilters()) {
        auto* card = new FilterChoice(filter, scale, page->font());
        card->setChecked(filter.id == settings.filter());
        group->addButton(card);
        all.push_back(card);
        if (all.size() == 1 || card->isChecked()) first = card;
        connect(card, &QAbstractButton::clicked, this, [this, id = filter.id] {
            settings.setFilter(id);
            emit filterChanged();
        });
    }
    auto* made = new QWidget;
    group->setParent(made);
    auto* layout = new QVBoxLayout(made);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(sized(12));
    constexpr size_t IN_ROW = 3;
    for (size_t i = 0; i < all.size(); i += IN_ROW) layout->addWidget(row({all.begin() + std::ptrdiff_t(i), all.begin() + std::ptrdiff_t(std::min(all.size(), i + IN_ROW))}, 12));
    return made;
}

QWidget* SetupPage::ready() {
    const auto missing = needed ? missingBiosText(*needed) : QString();
    if (missing.isEmpty()) return new QWidget;
    auto* card = new Card;
    auto* name = new QLabel(text("bios_needed_title"));
    auto font = page->font();
    auto* detail = noteLabel(missing);
    detail->setFont(font);
    font.setBold(true);
    name->setFont(font);
    auto* texts = new QVBoxLayout;
    texts->setSpacing(sized(4));
    texts->addWidget(name);
    texts->addWidget(detail);
    auto* inside = new QWidget;
    auto* layout = new QHBoxLayout(inside);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(sized(20));
    layout->addLayout(texts, 1);
    layout->addWidget(button(text("bios_needed_which"), false, [this] { emit showBios(); }), 0, Qt::AlignVCenter);
    card->add(inside);
    card->setFixedWidth(sized(560));
    return row({card}, 0);
}

} // namespace app
