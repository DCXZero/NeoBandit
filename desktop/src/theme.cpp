// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "theme.h"

#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QIconEngine>
#include <QMainWindow>
#include <QMenu>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QStyleHints>
#include <QStyledItemDelegate>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <tuple>

#ifdef _WIN32
#include <windows.h>
#endif

#include "translate.h"

namespace app {

namespace {

struct Colors {
    QRgb window, base, raised, hover, line, text, muted, disabled, highlight, highlightedText, accent;
};

// Neutral greys, so that the covers stand out; the accent (see accentOf) for what's chosen or on, the focus and links.
constexpr Colors DARK {0xff1f1f1f, 0xff191919, 0xff282828, 0xff333333, 0xff2e2e2e, 0xffececec, 0xff9c9c9c, 0xff646464, 0xff0067b8, 0xffffffff, 0xff4bb2ff};
constexpr Colors LIGHT {0xfff3f3f3, 0xffffffff, 0xffffffff, 0xffe6e6e6, 0xffdadada, 0xff1c1c1c, 0xff666666, 0xffa6a6a6, 0xff0067b8, 0xffffffff, 0xff006399};

/** The user's colour in Windows: as chosen, and lighter and darker, to be seen on dark and on light. */
struct Accent {
    QRgb base = 0, light = 0, dark = 0;
    bool operator==(const Accent&) const = default;
};

/** Nothing: the system doesn't say, and the app's own is used. */
Accent systemAccent() {
#ifdef _WIN32
    // Eight colours, from the lightest: red, green, blue and nothing. (QSettings would take them for text.)
    uchar shades[32] = {};
    DWORD size = sizeof shades;
    const auto shade = [&](int i) { return qRgb(shades[i * 4], shades[i * 4 + 1], shades[i * 4 + 2]); };
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"AccentPalette",
                     RRF_RT_REG_BINARY, nullptr, shades, &size) == ERROR_SUCCESS && size == sizeof shades) return {shade(3), shade(1), shade(4)};
#endif
    return {};
}

struct Preset {
    const char *id, *name;
    Accent accent;
};
// Tailwind CSS's (MIT License, Copyright (c) Tailwind Labs, Inc.), except brown.
// The same on Android (APP_COLOR_PRESETS in LemuroidTheme.kt): [base] is the colour itself, [light] the accent on dark and [dark] on light.
constexpr Preset PRESETS[] = {
    {"red", later("Red"), {0xffdc2626, 0xfff87171, 0xffb91c1c}},
    {"orange", later("Orange"), {0xfff97316, 0xfffb923c, 0xffc2410c}},
    {"amber", later("Amber"), {0xfff59e0b, 0xfffbbf24, 0xffb45309}},
    {"yellow", later("Yellow"), {0xffeab308, 0xfffacc15, 0xffa16207}},
    {"lime", later("Lime"), {0xff84cc16, 0xffa3e635, 0xff4d7c0f}},
    {"green", later("Green"), {0xff22c55e, 0xff4ade80, 0xff15803d}},
    {"emerald", later("Emerald"), {0xff10b981, 0xff34d399, 0xff047857}},
    {"teal", later("Teal"), {0xff14b8a6, 0xff2dd4bf, 0xff0f766e}},
    {"cyan", later("Cyan"), {0xff06b6d4, 0xff22d3ee, 0xff0e7490}},
    {"sky", later("Sky"), {0xff0ea5e9, 0xff38bdf8, 0xff0369a1}},
    {"blue", later("Blue"), {0xff2563eb, 0xff60a5fa, 0xff1d4ed8}},
    {"indigo", later("Indigo"), {0xff4f46e5, 0xff818cf8, 0xff4338ca}},
    {"violet", later("Violet"), {0xff7c3aed, 0xffa78bfa, 0xff6d28d9}},
    {"purple", later("Purple"), {0xff9333ea, 0xffc084fc, 0xff7e22ce}},
    {"fuchsia", later("Fuchsia"), {0xffc026d3, 0xffe879f9, 0xffa21caf}},
    {"pink", later("Pink"), {0xffdb2777, 0xfff472b6, 0xffbe185d}},
    {"rose", later("Rose"), {0xffe11d48, 0xfffb7185, 0xffbe123c}},
    {"brown", later("Brown"), {0xff966440, 0xffc69a7b, 0xff7d5236}},
    {"slate", later("Slate"), {0xff64748b, 0xff94a3b8, 0xff475569}},
    {"gray", later("Gray"), {0xff737373, 0xffa3a3a3, 0xff525252}},
};
constexpr const char* BLUE = "blue";

/** Behind the windows: from their colour to the tint's. The same: none. */
struct Tint {
    QRgb window = 0, most = 0;
    bool shows() const { return window != most; }
};
Tint tint;

/** Nothing when the system's isn't used. */
std::optional<Accent> systemInUse;

const Preset* presetOf(const QString& id) {
    const auto* found = std::ranges::find_if(PRESETS, [&](const Preset& preset) { return id == preset.id; });
    return found != std::end(PRESETS) ? found : nullptr;
}

/** The system's when none of the presets is chosen, or blue where it has none. */
Accent accentOf(const QString& id) {
    if (const auto* preset = presetOf(id)) return preset->accent;
    const auto system = systemAccent();
    systemInUse = system;
    return system == Accent {} ? presetOf(BLUE)->accent : system;
}

/** As on Android: cards and bars stay a little lighter, to be seen. */
Colors pureBlack(Colors colors) {
    colors.window = colors.base = 0xff000000;
    colors.raised = 0xff141414;
    colors.hover = 0xff242424;
    colors.line = 0xff222222;
    colors.text = 0xffffffff;
    return colors;
}

/** What's raised is a little darker, to be seen. */
Colors plainWhite(Colors colors) {
    colors.window = 0xffffffff;
    colors.raised = 0xfff3f3f3;
    return colors;
}

/** White can't be read on it. */
bool isLightColor(QRgb color) {
    const auto linear = [](int part) { return std::pow(part / 255.0, 2.2); };
    return 0.2126 * linear(qRed(color)) + 0.7152 * linear(qGreen(color)) + 0.0722 * linear(qBlue(color)) > 0.3;
}

Colors withAccent(Colors colors, const Accent& accent, bool dark) {
    colors.highlight = accent.base;
    colors.highlightedText = isLightColor(accent.base) ? 0xff000000 : 0xffffffff;
    colors.accent = dark ? accent.light : accent.dark;
    return colors;
}

QPalette paletteOf(const Colors& c) {
    QPalette palette;
    const auto set = [&](QPalette::ColorRole role, QRgb color) { palette.setColor(role, QColor::fromRgb(color)); };
    set(QPalette::Window, c.window);
    set(QPalette::WindowText, c.text);
    set(QPalette::Base, c.base);
    set(QPalette::AlternateBase, c.raised);
    set(QPalette::Text, c.text);
    set(QPalette::PlaceholderText, c.muted);
    set(QPalette::Button, c.raised);
    set(QPalette::ButtonText, c.text);
    set(QPalette::BrightText, c.accent);
    set(QPalette::ToolTipBase, c.raised);
    set(QPalette::ToolTipText, c.text);
    set(QPalette::Highlight, c.highlight);
    set(QPalette::HighlightedText, c.highlightedText);
    set(QPalette::Link, c.accent);
    set(QPalette::LinkVisited, c.accent);
    set(QPalette::Accent, c.accent);
    set(QPalette::Light, c.hover);
    set(QPalette::Midlight, c.hover);
    set(QPalette::Mid, c.line);
    set(QPalette::Dark, c.line);
    set(QPalette::Shadow, c.base);
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::HighlightedText}) {
        palette.setColor(QPalette::Disabled, role, QColor::fromRgb(c.disabled));
    }
    palette.setColor(QPalette::Disabled, QPalette::Highlight, QColor::fromRgb(c.hover));
    palette.setColor(QPalette::Disabled, QPalette::Accent, QColor::fromRgb(c.disabled));
    return palette;
}

// @names are the colours above.
const char* const STYLE = R"(
    QToolTip { background: @raised; color: @text; border: 1px solid @line; border-radius: 4px; padding: 4px; }
    QMenuBar { background: transparent; padding: 1px 6px; }
    QMenuBar::item { padding: 4px 10px; border-radius: 5px; background: transparent; }
    QMenuBar::item:selected { background: @hover; }
    QMenu { background: @window; border: 1px solid @line; border-radius: 7px; padding: 5px; }
    QMenu::item { padding: 6px 28px 6px 10px; border-radius: 5px; }
    QMenu::item:selected { background: @hover; }
    QMenu::item:disabled { color: @disabled; background: transparent; }
    QMenu::separator { height: 1px; background: @line; margin: 5px 8px; }
    QMenu::icon { padding-left: 8px; }
    QMenu::indicator { width: 14px; height: 14px; left: 8px; }

    QToolBar { background: transparent; border: 0; border-bottom: 1px solid @line; padding: 2px 8px; spacing: 2px; }
    QToolBar::separator { background: @disabled; width: 1px; margin: 8px 5px; }
    QToolButton { border: 0; border-radius: 6px; padding: 5px 8px; background: transparent; color: @text; }
    QToolBar QToolButton { min-width: 50px; padding: 8px 4px; }
    QToolButton:hover { background: @hover; }
    QToolButton:pressed, QToolButton:checked { background: @raised; }
    QToolButton:disabled { color: @disabled; }
    QToolButton::menu-indicator { image: none; }

    QListWidget#sidebar { background: transparent; outline: 0; padding: 6px; }
    QListWidget#sidebar::item { padding: 4px 8px; border-radius: 6px; }
    QListWidget#sidebar::item:hover:enabled:!selected { background: @hover; }
    QListWidget#sidebar::item:selected { background: @highlight; color: @highlightedText; }
    QFrame#card { background: @window; border: 1px solid @line; border-radius: 12px; }
    QWidget#library { background: @pane; }
    QListView#games, QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; }
    QFrame#section { background: @pane; border: 1px solid @line; border-radius: 10px; }
    QPushButton#tab { background: transparent; border: 1px solid transparent; padding: 6px 16px; }
    QPushButton#tab:hover { background: @hover; }
    QPushButton#tab:checked { background: @highlight; color: @highlightedText; }
    QPushButton#tab:focus { border-color: @accent; }
    QLabel#sizeText { background: @raised; border: 1px solid @line; border-radius: 6px; padding: 4px 8px; }
    QListWidget#folders { border: 1px solid @line; border-radius: 6px; padding: 4px; }
    QTreeWidget { outline: 0; selection-background-color: @hover; selection-color: @text; }
    QTreeWidget::item { min-height: 28px; padding: 0 4px; border: 0; }
    QTreeWidget::item:selected { background: @hover; }
    QTreeWidget#files::item { min-height: 24px; padding-right: 28px; }
    QSplitter::handle { background: @line; }
    QStatusBar { background: transparent; color: @muted; border-top: 1px solid @line; }
    QStatusBar::item { border: 0; }

    QPushButton { background: @raised; border: 1px solid @line; border-radius: 6px; padding: 6px 14px; }
    QPushButton:hover { background: @hover; }
    QPushButton:pressed { background: @base; }
    QPushButton:focus { border-color: @accent; }
    QPushButton:disabled { color: @disabled; }
    QPushButton#code { padding: 0 8px; min-height: 34px; }
    QPushButton#code:pressed { border-color: @accent; }
    QDialogButtonBox { dialogbuttonbox-buttons-have-icons: 0; }
    QCheckBox { spacing: 8px; }
    QCheckBox::indicator, QTreeView::indicator, QListView::indicator { width: 16px; height: 16px; border: 1px solid @disabled; border-radius: 4px; background: @base; }
    QCheckBox::indicator:hover { border-color: @accent; }
    QCheckBox::indicator:checked, QTreeView::indicator:checked, QListView::indicator:checked { background: @accent; border-color: @accent; image: url(:/icons/@check.png); }
    QCheckBox::indicator:disabled { border-color: @line; }
    QLineEdit, QComboBox { background: @raised; border: 1px solid @line; border-radius: 6px; padding: 5px 8px; }
    QLineEdit:focus, QComboBox:focus { border-color: @accent; }
    QComboBox:hover { background: @hover; }
    QComboBox::drop-down { border: 0; width: 24px; }
    QComboBox::down-arrow { image: url(:/icons/arrow.png); width: 18px; height: 18px; }
    QComboBox { combobox-popup: 0; }
    QComboBox QAbstractItemView { background: @window; border: 1px solid @line; border-radius: 7px; padding: 4px; outline: 0; }
    QComboBox QAbstractItemView::item { min-height: 28px; padding: 0 8px; border-radius: 5px; color: @text; }
    QComboBox QAbstractItemView::item:selected { background: @hover; }
    QHeaderView::section { background: @window; color: @muted; border: 0; border-bottom: 1px solid @line; padding: 6px 8px; }

    QSlider { min-height: 20px; }
    QProgressBar { border: 0; border-radius: 3px; background: @hover; }
    QProgressBar::chunk { border-radius: 3px; background: @accent; }
    QSlider::groove:horizontal { height: 4px; border-radius: 2px; background: @hover; }
    QSlider::sub-page:horizontal { border-radius: 2px; background: @accent; }
    QSlider::sub-page:horizontal:disabled { background: @disabled; }
    QSlider::handle:horizontal { width: 14px; height: 14px; margin: -5px 0; border-radius: 7px; background: @accent; }
    QSlider::handle:horizontal:disabled { background: @disabled; }

    QScrollBar:vertical { background: transparent; width: 12px; }
    QScrollBar:horizontal { background: transparent; height: 12px; }
    QScrollBar::handle { background: @disabled; border-radius: 4px; margin: 2px; }
    QScrollBar::handle:vertical { min-height: 32px; }
    QScrollBar::handle:horizontal { min-width: 32px; }
    QScrollBar::handle:hover, QScrollBar::handle:pressed { background: @muted; }
    QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
    QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
)";

QString styleOf(const Colors& c, bool dark, bool tints) {
    // The longer names first: one may start like another.
    const std::pair<const char*, QRgb> names[] = {
        {"@highlightedText", c.highlightedText}, {"@highlight", c.highlight}, {"@window", c.window}, {"@base", c.base}, {"@raised", c.raised},
        {"@hover", c.hover}, {"@line", c.line}, {"@text", c.text}, {"@muted", c.muted}, {"@disabled", c.disabled}, {"@accent", c.accent},
    };
    QString style = STYLE;
    for (const auto& [name, color] : names) style.replace(name, QColor::fromRgb(color).name());
    // Lets the tint through.
    auto pane = QColor::fromRgb(c.base);
    if (tints) pane.setAlpha(dark ? 70 : 120);
    style.replace("@pane", pane.name(QColor::HexArgb));
    return style.replace("@check", dark ? "check-dark" : "check-light");
}

/** A white picture, painted in the palette's colour of the moment. */
class TintedIcon : public QIconEngine {
public:
    explicit TintedIcon(const QString& file) : mask(file) {}

    void paint(QPainter* painter, const QRect& place, QIcon::Mode mode, QIcon::State state) override {
        painter->drawPixmap(place, scaledPixmap(place.size(), mode, state, painter->device()->devicePixelRatio()));
    }
    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override { return scaledPixmap(size, mode, state, 1); }
    QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State, qreal ratio) override {
        const auto role = mode == QIcon::Selected ? QPalette::HighlightedText : QPalette::ButtonText;
        auto result = QPixmap::fromImage(tinted(mask.scaled((QSizeF(size) * ratio).toSize(), Qt::KeepAspectRatio, Qt::SmoothTransformation),
                                                QApplication::palette().color(mode == QIcon::Disabled ? QPalette::Disabled : QPalette::Active, role)));
        result.setDevicePixelRatio(ratio);
        return result;
    }
    QIconEngine* clone() const override { return new TintedIcon(*this); }

private:
    QImage mask;
};

/** Puts the light behind windows. And the system draws those of menus and tooltips square: without its frame and background, the style's round corners show. */
class WindowDresser : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject* object, QEvent* event) override {
        if (event->type() == QEvent::Paint && object->isWidgetType()) {
            auto* window = static_cast<QWidget*>(object);
            if (window->isWindow() && !window->testAttribute(Qt::WA_TranslucentBackground) && (qobject_cast<QDialog*>(window) != nullptr || qobject_cast<QMainWindow*>(window) != nullptr)) {
                QPainter painter(window);
                painter.setClipRegion(static_cast<QPaintEvent*>(event)->region());
                paintTint(painter, *window);
            }
        }
        if (event->type() == QEvent::Polish) {
            if (auto* list = qobject_cast<QComboBox*>(object)) {
                // Its own doesn't follow the style.
                list->setItemDelegate(new QStyledItemDelegate(list));
                list->setMaxVisibleItems(14);
            }
            // The tooltips' and the drop-down lists' classes are Qt's own.
            auto* popup = qobject_cast<QMenu*>(object) != nullptr || object->inherits("QTipLabel") || object->inherits("QComboBoxPrivateContainer") ? static_cast<QWidget*>(object) : nullptr;
            if (popup != nullptr && !popup->testAttribute(Qt::WA_TranslucentBackground)) {
                popup->setWindowFlags(popup->windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
                popup->setAttribute(Qt::WA_TranslucentBackground);
            }
        }
        return false;
    }
};

} // namespace

std::vector<AccentColor> accentColors() {
    std::vector<AccentColor> colors;
    for (const auto& preset : PRESETS) colors.push_back({preset.id, tl(preset.name), QColor::fromRgb(preset.accent.base)});
    return colors;
}

bool systemHasAccent() { return systemAccent() != Accent {}; }

QString accentInUse(const QString& chosen) {
    if (presetOf(chosen) != nullptr) return chosen;
    return systemHasAccent() ? "system" : BLUE;
}

void applyTheme(const Look& look) {
    const auto& theme = look.theme;
    auto* hints = QGuiApplication::styleHints();
    // Also the windows' title bars.
    const bool black = theme == "black";
    if (theme == "dark" || black) hints->setColorScheme(Qt::ColorScheme::Dark);
    else if (theme == "light") hints->setColorScheme(Qt::ColorScheme::Light);
    else hints->unsetColorScheme();
    // Some Linux desktops don't say.
    const bool dark = theme == "dark" || black || (theme != "light" && hints->colorScheme() != Qt::ColorScheme::Light);
    systemInUse.reset();
    const auto colors = withAccent(black ? pureBlack(DARK) : dark ? DARK : look.tint ? LIGHT : plainWhite(LIGHT), accentOf(look.color), dark);
    tint = {.window = colors.window, .most = look.tint && !black ? tintOf(colors.window, colors.highlight) : colors.window};
    QApplication::setPalette(paletteOf(colors));
    static auto* dresser = [] {
        auto* filter = new WindowDresser(qApp);
        qApp->installEventFilter(filter);
        return filter;
    }();
    Q_UNUSED(dresser)
    qApp->setStyleSheet(styleOf(colors, dark, tint.shows()));
}

QRgb tintOf(QRgb window, QRgb accent) {
    // What the accent has over a gray that's as bright. Pale ones tint less.
    constexpr float PALE = 48, DARK_MOST = 15, LIGHT_MOST = 10;
    const std::array from {qRed(window), qGreen(window), qBlue(window)}, to {qRed(accent), qGreen(accent), qBlue(accent)};
    const float gray = 0.2126f * float(to[0]) + 0.7152f * float(to[1]) + 0.0722f * float(to[2]);
    const float range = float(std::ranges::max(to) - std::ranges::min(to)), most = qGreen(window) < 128 ? DARK_MOST : LIGHT_MOST;
    const auto part = [&](size_t i) { return std::clamp(int(std::lround(float(from[i]) + (float(to[i]) - gray) * most / std::max(range, PALE))), 0, 255); };
    return qRgb(part(0), part(1), part(2));
}

float tintAt(float x, float y) {
    const float away = std::hypot((x - 0.34f) / 0.6f, (y - 0.45f) / 1.1f), much = std::clamp((1 - away) / 0.75f, 0.0f, 1.0f);
    return much * much * (3 - 2 * much);
}

void paintTint(QPainter& painter, const QWidget& window) {
    if (!tint.shows()) return;
    using Kind = std::tuple<QSize, qreal, QRgb, QRgb>;
    // The last ones, the newest first: a dialog and the window under it are painted by turns.
    static std::vector<std::pair<Kind, QPixmap>> pictures;
    constexpr size_t MOST = 3;
    const auto ratio = window.devicePixelRatioF();
    const auto size = (QSizeF(window.size()) * ratio).toSize();
    const Kind kind {size, ratio, tint.window, tint.most};
    auto found = std::ranges::find(pictures, kind, &std::pair<Kind, QPixmap>::first);
    if (found == pictures.end()) {
        const std::array from {float(qRed(tint.window)), float(qGreen(tint.window)), float(qBlue(tint.window))};
        const std::array to {float(qRed(tint.most)), float(qGreen(tint.most)), float(qBlue(tint.most))};
        QImage image(size, QImage::Format_RGB32);
        for (int y = 0; y < size.height(); y++) {
            auto* line = reinterpret_cast<QRgb*>(image.scanLine(y));
            for (int x = 0; x < size.width(); x++) {
                const float much = tintAt(float(x) / float(size.width()), float(y) / float(size.height()));
                // Less than a step of noise: without it, so few steps so far apart are seen as bands.
                const uint32_t mixed = (uint32_t(x) * 73856093u ^ uint32_t(y) * 19349663u) * 2654435761u;
                const float noise = float(mixed >> 24) / 256;
                const auto part = [&](size_t i) { return int(from[i] + (to[i] - from[i]) * much + noise); };
                line[x] = qRgb(part(0), part(1), part(2));
            }
        }
        auto picture = QPixmap::fromImage(std::move(image));
        picture.setDevicePixelRatio(ratio);
        if (pictures.size() == MOST) pictures.pop_back();
        found = pictures.insert(pictures.begin(), {kind, std::move(picture)});
    }
    painter.drawPixmap(0, 0, found->second);
}

bool accentChanged() { return systemInUse && systemAccent() != *systemInUse; }

QImage tinted(const QImage& mask, const QColor& color) {
    // Not with QPainter's SourceIn: Qt 6.11 leaves the edges, which are half solid, as bright as the rest.
    auto image = mask.convertToFormat(QImage::Format_ARGB32);
    const QRgb rgb = color.rgb() & RGB_MASK;
    for (int y = 0; y < image.height(); y++) {
        auto* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < image.width(); x++) line[x] = rgb | (line[x] & ~RGB_MASK);
    }
    return image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

QIcon icon(const QString& name) { return QIcon(new TintedIcon(":/icons/" + name + ".png")); }

} // namespace app
