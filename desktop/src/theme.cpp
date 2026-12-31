// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "theme.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QIconEngine>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QStyleHints>
#include <QStyleOptionButton>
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

// The same on Android (plainBackground() in LemuroidTheme.kt). Neutral greys, so that the covers stand out, all of them Tailwind CSS's: on dark,
// neutral-900 behind and neutral-800 for what's raised. The accent (see accentOf) for what's chosen or on, the focus and links.
constexpr Colors DARK {0xff171717, 0xff171717, 0xff262626, 0xff404040, 0xff404040, 0xffe5e5e5, 0xffa3a3a3, 0xff737373, 0xff0067b8, 0xffffffff, 0xff4bb2ff};
constexpr Colors LIGHT {0xfff5f5f5, 0xffffffff, 0xffffffff, 0xffe5e5e5, 0xffd4d4d4, 0xff171717, 0xff525252, 0xffa3a3a3, 0xff0067b8, 0xffffffff, 0xff006399};

/** The user's colour in the system: as chosen, and lighter and darker, to be seen on dark and on light. */
struct Accent {
    QRgb base = 0, light = 0, dark = 0;
    bool operator==(const Accent&) const = default;
};

#ifndef _WIN32
/** From 1, the same, to 21, black on white. */
double contrast(QRgb one, QRgb other) {
    const auto light = [](QRgb color) {
        const auto linear = [](int part) { return part <= 10 ? part / 255.0 / 12.92 : std::pow((part / 255.0 + 0.055) / 1.055, 2.4); };
        return 0.2126 * linear(qRed(color)) + 0.7152 * linear(qGreen(color)) + 0.0722 * linear(qBlue(color)) + 0.05;
    };
    const double a = light(one), b = light(other);
    return std::max(a, b) / std::min(a, b);
}

/** [color], only as much lighter or darker as it must be to be read on [behind]. */
QRgb readableOn(QRgb color, QRgb behind) {
    constexpr double ENOUGH = 4.5;
    const float step = qGreen(behind) < 128 ? 0.01f : -0.01f;
    const auto from = QColor::fromRgb(color).toHsl();
    auto now = color;
    for (float light = from.lightnessF(); contrast(now, behind) < ENOUGH && light > 0 && light < 1; light += step) {
        now = QColor::fromHslF(std::max(from.hslHueF(), 0.0f), from.hslSaturationF(), std::clamp(light + step, 0.0f, 1.0f)).rgb();
    }
    return now;
}

/** What the desktop's portal answered last (see askSystemLook). */
struct {
    Accent accent;
    Qt::ColorScheme scheme = Qt::ColorScheme::Unknown;
} answered;
#endif

/** Nothing: the system doesn't say, and the app's own is used. */
Accent systemAccent() {
#ifdef _WIN32
    // Eight colours, from the lightest: red, green, blue and nothing. (QSettings would take them for text.)
    uchar shades[32] = {};
    DWORD size = sizeof shades;
    const auto shade = [&](int i) { return qRgb(shades[i * 4], shades[i * 4 + 1], shades[i * 4 + 2]); };
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"AccentPalette",
                     RRF_RT_REG_BINARY, nullptr, shades, &size) == ERROR_SUCCESS && size == sizeof shades) return {shade(3), shade(1), shade(4)};
    return {};
#else
    return answered.accent;
#endif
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
constexpr const char* SKY = "sky";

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

/** The system's when none of the presets is chosen, or sky where it has none. */
Accent accentOf(const QString& id) {
    if (const auto* preset = presetOf(id)) return preset->accent;
    const auto system = systemAccent();
    systemInUse = system;
    return system == Accent {} ? presetOf(SKY)->accent : system;
}

/** As on Android: cards and bars stay a little lighter, to be seen. */
Colors pureBlack(Colors colors) {
    colors.window = colors.base = 0xff000000;
    colors.raised = 0xff171717;
    colors.hover = colors.line = 0xff262626;
    colors.text = 0xffffffff;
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

// @names are the colours above. The boxes whose border is transparent here, and the lines, are painted by paintBoxes(): only their room is set here.
const char* const STYLE = R"(
    QToolTip { background: transparent; color: @text; border: 1px solid transparent; padding: 4px; }
    QMenuBar { background: transparent; padding: 1px 6px; }
    QMenuBar::item { padding: 4px 10px; border-radius: 5px; background: transparent; }
    QMenuBar::item:selected { background: @hover; }
    QMenu { background: transparent; border: 1px solid transparent; padding: 5px; }
    QMenu::item { padding: 6px 28px 6px 10px; border-radius: 5px; }
    QMenu::item:selected { background: @hover; }
    QMenu::item:disabled { color: @disabled; background: transparent; }
    QMenu::separator { height: 1px; background: transparent; margin: 5px 8px; }
    QMenu::icon { padding-left: 8px; }
    QMenu::indicator { width: 14px; height: 14px; left: 8px; }

    QToolBar { background: transparent; border: 0; border-bottom: 1px solid transparent; padding: 2px 8px; spacing: 2px; }
    QToolBar::separator { background: transparent; width: 1px; margin: 8px 5px; }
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
    QWidget#library, QListView#games, QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; }
    QFrame#section { background: transparent; border: 1px solid transparent; }
    QPushButton#tab { padding: 6px 16px; }
    QPushButton#tab:checked, QPushButton#primary { color: @highlightedText; }
    QPushButton#primary { font-weight: 600; }
    QFrame#warning QLabel { color: @warning; }
    QFrame#caution QLabel { color: @caution; }
    QLabel#sizeText { background: transparent; border: 1px solid transparent; padding: 4px 8px; }
    QListWidget#folders { border: 1px solid transparent; padding: 4px; }
    QTreeWidget { outline: 0; selection-background-color: @hover; selection-color: @text; }
    QTreeWidget::item { min-height: 28px; padding: 0 4px; border: 0; }
    QTreeWidget::item:selected { background: @hover; }
    QTreeWidget#files, QTreeWidget#files QHeaderView, QTreeWidget#files QHeaderView::section { background: transparent; }
    QTreeWidget#files::item { min-height: 24px; padding-right: 20px; }
    QSplitter::handle { background: transparent; }
    QStatusBar { background: transparent; color: @muted; border-top: 1px solid transparent; }
    QStatusBar::item { border: 0; }

    QPushButton { background: transparent; border: 1px solid transparent; padding: 6px 14px; }
    QPushButton:disabled { color: @disabled; }
    QPushButton#danger { color: @danger; }
    QPushButton#code { padding: 0 8px; min-height: 34px; }
    QDialogButtonBox { dialogbuttonbox-buttons-have-icons: 0; }
    QCheckBox { spacing: 8px; }
    QCheckBox::indicator { width: 16px; height: 16px; border: 1px solid transparent; background: transparent; }
    QCheckBox::indicator:checked { image: url(:/icons/@check.png); }
    QTreeView::indicator, QListView::indicator { width: 16px; height: 16px; border: 1px solid @disabled; border-radius: 4px; background: @base; }
    QTreeView::indicator:checked, QListView::indicator:checked { background: @accent; border-color: @accent; image: url(:/icons/@check.png); }
    QLineEdit, QComboBox { background: transparent; border: 1px solid transparent; padding: 5px 8px; }
    QComboBox::drop-down { border: 0; width: 24px; }
    QComboBox::down-arrow { image: url(:/icons/arrow.png); width: 18px; height: 18px; }
    QComboBox { combobox-popup: 0; }
    QComboBox QAbstractItemView { background: transparent; border: 1px solid transparent; padding: 4px; outline: 0; }
    QComboBox QAbstractItemView::item { min-height: 28px; padding: 0 8px; border-radius: 5px; color: @text; }
    QComboBox QAbstractItemView::item:selected { background: @hover; }
    QTreeWidget#files QHeaderView::section:hover { color: @text; }
    QHeaderView::section { background: @window; color: @muted; border: 0; border-bottom: 1px solid @line; padding: 6px 8px; }

    QSlider { min-height: 20px; }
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

QString styleOf(const Colors& c, bool dark) {
    // The longer names first: one may start like another.
    const std::pair<const char*, QRgb> names[] = {
        {"@highlightedText", c.highlightedText}, {"@highlight", c.highlight}, {"@window", c.window}, {"@base", c.base}, {"@raised", c.raised},
        {"@hover", c.hover}, {"@line", c.line}, {"@text", c.text}, {"@muted", c.muted}, {"@disabled", c.disabled}, {"@accent", c.accent},
    };
    QString style = STYLE;
    for (const auto& [name, color] : names) style.replace(name, QColor::fromRgb(color).name());
    style.replace("@warning", QColor::fromRgb(warningColors().text).name());
    style.replace("@danger", QColor::fromRgb(warningColors().icon).name());
    style.replace("@caution", QColor::fromRgb(warningColors(true).text).name());
    return style.replace("@check", dark ? "check-dark" : "check-light");
}

/** The ones in use, for paintBoxes(). */
Colors shown = DARK;
/** Panels, and what's on them: on dark, each as much lighter than what's behind it, and the tint shows through. */
QRgb pane = 0;

// Tailwind CSS's reds: 950, 900, 200 and 400; 50, 200, 800 and 600.
constexpr WarningColors WARNING_ON_DARK {0xff450a0a, 0xff7f1d1d, 0xfffecaca, 0xfff87171}, WARNING_ON_LIGHT {0xfffef2f2, 0xfffecaca, 0xff991b1b, 0xffdc2626};
// The same steps of its yellows.
constexpr WarningColors CAUTION_ON_DARK {0xff422006, 0xff713f12, 0xfffef08a, 0xfffacc15}, CAUTION_ON_LIGHT {0xfffefce8, 0xfffef08a, 0xff854d0e, 0xffca8a04};

/** The thinnest line, about one point, in the screen's own pixels. */
qreal thinLine(const QTransform& toScreen) { return std::max(1.0, std::floor(toScreen.m11() + 0.01)); }

/** The screen's whole pixels inside a place. At a scale such as 125 % its sides may be between two of them, where lines would be blurred or half cut off. */
QRectF wholePixels(const QTransform& toScreen, const QRectF& place) {
    const auto on = toScreen.mapRect(place);
    return {QPointF(std::ceil(on.left() - 0.01), std::ceil(on.top() - 0.01)), QPointF(std::floor(on.right() + 0.01), std::floor(on.bottom() + 0.01))};
}

/** A round box with a thin border: as sharp and as thick on each side, at any scale. */
void paintBox(QPainter& painter, const QRectF& place, QRgb fill, QRgb line, qreal radius) {
    const auto toScreen = painter.deviceTransform();
    const qreal thick = thinLine(toScreen), half = thick / 2;
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor::fromRgba(line), thick / toScreen.m11()));
    painter.setBrush(QColor::fromRgba(fill));
    painter.drawRoundedRect(toScreen.inverted().mapRect(wholePixels(toScreen, place).adjusted(half, half, -half, -half)), radius, radius);
}

/** From a place's left and top, along its longer side. */
void paintLine(QPainter& painter, const QRectF& place, QRgb color) {
    const auto toScreen = painter.deviceTransform();
    auto on = wholePixels(toScreen, place);
    const auto from = toScreen.map(place.topLeft());
    if (place.height() > place.width()) on = QRectF(std::round(from.x()), on.top(), thinLine(toScreen), on.height());
    else on = QRectF(on.left(), std::round(from.y()), on.width(), thinLine(toScreen));
    painter.fillRect(toScreen.inverted().mapRect(on), QColor::fromRgba(color));
}

/** The boxes and lines of the app's widgets, under what they show. The style's own aren't on whole pixels. */
void paintBoxes(QWidget& widget) {
    const QRectF all = widget.rect();
    const bool usable = widget.isEnabled(), hovered = usable && widget.underMouse(), focused = usable && widget.hasFocus();
    const auto name = widget.objectName();
    const auto box = [&](QRgb fill, QRgb line, qreal radius) {
        QPainter painter(&widget);
        paintBox(painter, all, fill, line, radius);
    };
    const auto line = [&](const QRectF& place, QRgb color) {
        QPainter painter(&widget);
        paintLine(painter, place, color);
    };
    if (const auto* button = qobject_cast<QPushButton*>(&widget)) {
        const bool tab = name == "tab", pressed = button->isDown();
        const bool primary = name == "primary" && usable;
        const QRgb fill = primary ? (pressed || hovered ? QColor::fromRgb(shown.highlight).lighter(112).rgb() : shown.highlight) : tab && button->isChecked() ? shown.highlight : pressed && !tab ? shown.base : hovered ? shown.hover : tab ? 0 : pane;
        box(fill, primary && !focused ? shown.highlight : primary ? shown.text : focused || (pressed && name == "code") ? shown.accent : tab ? 0 : shown.line, 6);
    } else if (qobject_cast<QComboBox*>(&widget) != nullptr) {
        box(hovered ? shown.hover : pane, focused ? shown.accent : shown.line, 6);
    } else if (qobject_cast<QLineEdit*>(&widget) != nullptr) {
        box(pane, focused ? shown.accent : shown.line, 6);
    } else if (const auto* check = qobject_cast<QCheckBox*>(&widget)) {
        QStyleOptionButton option;
        option.initFrom(check);
        const QRectF place = check->style()->subElementRect(QStyle::SE_CheckBoxIndicator, &option, check);
        QPainter painter(&widget);
        paintBox(painter, place, check->isChecked() ? shown.accent : shown.base, !usable ? shown.line : check->isChecked() || hovered ? shown.accent : shown.disabled, 4);
    } else if (name == "section") {
        box(pane, shown.line, 10);
    } else if (name == "warning" || name == "caution") {
        const auto colors = warningColors(name == "caution");
        box(colors.fill, colors.line, 8);
    } else if (name == "sizeText") {
        box(shown.raised, shown.line, 6);
    } else if (name == "folders") {
        box(0, shown.line, 6);
    } else if (const auto* menu = qobject_cast<QMenu*>(&widget)) {
        box(shown.raised, shown.line, 7);
        for (auto* action : menu->actions()) {
            if (action->isSeparator() && action->isVisible()) line(QRectF(menu->actionGeometry(action)).adjusted(8, 5, -8, -5), shown.line);
        }
    } else if (widget.inherits("QTipLabel")) {
        box(shown.raised, shown.line, 4);
    } else if (widget.inherits("QComboBoxListView")) {
        box(shown.raised, shown.line, 7);
    } else if (widget.inherits("QToolBarSeparator")) {
        line(all.adjusted(5, 8, -5, -8), shown.disabled);
    } else if (widget.inherits("QSplitterHandle")) {
        line(all, shown.line);
    } else if (widget.inherits("QToolBar")) {
        line({0, all.height() - 1, all.width(), 1}, shown.line);
    } else if (widget.inherits("QStatusBar")) {
        line({0, 0, all.width(), 1}, shown.line);
    }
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

/** Puts the light behind windows, and paints the boxes. And the system draws those of menus and tooltips square: without its frame and background, the style's round corners show. */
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
            paintBoxes(*window);
        }
        if (event->type() == QEvent::Polish) {
            if (qobject_cast<QPushButton*>(object) != nullptr || qobject_cast<QComboBox*>(object) != nullptr || qobject_cast<QCheckBox*>(object) != nullptr) {
                static_cast<QWidget*>(object)->setAttribute(Qt::WA_Hover);
            }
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

QColor systemAccentSample() { return QColor::fromRgb(systemAccent().base); }

QString accentInUse(const QString& chosen) {
    if (presetOf(chosen) != nullptr) return chosen;
    return systemHasAccent() ? "system" : SKY;
}

void applyTheme(const Look& look) {
    const auto& theme = look.theme;
    auto* hints = QGuiApplication::styleHints();
    // Also the windows' title bars.
    const bool black = theme == "black";
    if (theme == "dark" || black) hints->setColorScheme(Qt::ColorScheme::Dark);
    else if (theme == "light") hints->setColorScheme(Qt::ColorScheme::Light);
    else hints->unsetColorScheme();
    auto scheme = hints->colorScheme();
#ifndef _WIN32
    if (scheme == Qt::ColorScheme::Unknown) scheme = answered.scheme;
#endif
    // Some Linux desktops don't say.
    const bool dark = theme == "dark" || black || (theme != "light" && scheme != Qt::ColorScheme::Light);
    systemInUse.reset();
    const auto colors = withAccent(black ? pureBlack(DARK) : dark ? DARK : LIGHT, accentOf(look.color), dark);
    tint = look.tint && !black ? Tint {.window = besideTint(colors.window), .most = tintOf(colors.window, colors.highlight)} : Tint {};
    QApplication::setPalette(paletteOf(colors));
    static auto* dresser = [] {
        auto* filter = new WindowDresser(qApp);
        qApp->installEventFilter(filter);
        return filter;
    }();
    Q_UNUSED(dresser)
    shown = colors;
    pane = dark ? 0x10ffffff : colors.raised;
    qApp->setStyleSheet(styleOf(colors, dark));
}

QRgb besideTint(QRgb color) {
    constexpr int LESS = 3;
    return qGreen(color) < 128 ? qRgb(std::max(qRed(color) - LESS, 0), std::max(qGreen(color) - LESS, 0), std::max(qBlue(color) - LESS, 0)) : color;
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

QImage tintPicture(const QSize& size, QRgb window, QRgb most) {
    const std::array from {float(qRed(window)), float(qGreen(window)), float(qBlue(window))}, to {float(qRed(most)), float(qGreen(most)), float(qBlue(most))};
    QImage image(size, QImage::Format_RGB32);
    for (int y = 0; y < size.height(); y++) {
        auto* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < size.width(); x++) {
            const float much = tintAt(float(x) / float(size.width()), float(y) / float(size.height()));
            // Less than a step.
            const uint32_t mixed = (uint32_t(x) * 73856093u ^ uint32_t(y) * 19349663u) * 2654435761u;
            const float noise = float(mixed >> 24) / 256;
            const auto part = [&](size_t i) { return int(from[i] + (to[i] - from[i]) * much + noise); };
            line[x] = qRgb(part(0), part(1), part(2));
        }
    }
    return image;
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
        auto picture = QPixmap::fromImage(tintPicture(size, tint.window, tint.most));
        picture.setDevicePixelRatio(ratio);
        if (pictures.size() == MOST) pictures.pop_back();
        found = pictures.insert(pictures.begin(), {kind, std::move(picture)});
    }
    painter.drawPixmap(0, 0, found->second);
}

WarningColors warningColors(bool caution) {
    if (qGreen(shown.window) < 128) return caution ? CAUTION_ON_DARK : WARNING_ON_DARK;
    return caution ? CAUTION_ON_LIGHT : WARNING_ON_LIGHT;
}

void askSystemLook(QObject* owner, const std::function<void()>& changed, int wait) {
#ifdef _WIN32
    (void)owner, (void)wait;
    if (systemInUse && systemAccent() != *systemInUse) changed();
#else
    // Without a session's bus, dbus-send would start one.
    if (qEnvironmentVariableIsEmpty("DBUS_SESSION_BUS_ADDRESS")) return;
    // Not the owner's: an answer while it's being deleted would reach what's left of it.
    auto* tool = new QProcess(qApp);
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert("LC_ALL", "C");
    tool->setProcessEnvironment(environment);
    QObject::connect(tool, &QProcess::finished, owner, [tool, changed](int code) {
        const auto text = QString::fromLatin1(tool->readAllStandardOutput());
        tool->deleteLater();
        if (code != 0) return;
        auto now = decltype(answered) {};
        static const QRegularExpression COLOR(R"("accent-color"\s+variant\s+struct \{\s+double (\S+)\s+double (\S+)\s+double (\S+))"), SCHEME(R"("color-scheme"\s+variant\s+uint32 (\d+))");
        if (const auto found = COLOR.match(text); found.hasMatch()) {
            const std::array parts {found.captured(1).toDouble(), found.captured(2).toDouble(), found.captured(3).toDouble()};
            // Others: the user has none.
            if (std::ranges::all_of(parts, [](double part) { return part >= 0 && part <= 1; })) {
                const auto base = QColor::fromRgbF(float(parts[0]), float(parts[1]), float(parts[2])).rgb();
                now.accent = {base, readableOn(base, DARK.raised), readableOn(base, LIGHT.window)};
            }
        }
        const auto scheme = SCHEME.match(text).captured(1);
        now.scheme = scheme == "1" ? Qt::ColorScheme::Dark : scheme == "2" ? Qt::ColorScheme::Light : Qt::ColorScheme::Unknown;
        if (now.accent == answered.accent && now.scheme == answered.scheme) return;
        answered = now;
        changed();
    });
    QObject::connect(tool, &QProcess::errorOccurred, tool, [tool](QProcess::ProcessError error) { if (error == QProcess::FailedToStart) tool->deleteLater(); });
    tool->start("dbus-send", {"--session", "--print-reply", "--reply-timeout=5000", "--dest=org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
                              "org.freedesktop.portal.Settings.ReadAll", "array:string:org.freedesktop.appearance"}, QIODevice::ReadOnly);
    if (wait > 0) tool->waitForFinished(wait);
#endif
}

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
