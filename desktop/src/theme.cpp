// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "theme.h"

#include <QApplication>
#include <QEvent>
#include <QIconEngine>
#include <QMenu>
#include <QPainter>
#include <QPalette>
#include <QStyleHints>
#include <optional>

#ifdef _WIN32
#include <windows.h>
#endif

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
// Android's (LemuroidTheme.kt), made as there with Material's tones: [light] is its dark theme's accent and [dark] its light theme's.
// [base] is the colour itself, darker where white letters couldn't be read on it.
constexpr Preset PRESETS[] = {
    {"default", "Lemuroid-S", {0xff0067b8, 0xff4bb2ff, 0xff006399}},
    {"red", "Red", {0xffd82f2d, 0xffffb4ac, 0xffab342e}},
    {"orange", "Orange", {0xfffb8c00, 0xffffb77b, 0xff8f4e00}},
    {"yellow", "Yellow", {0xfffdd835, 0xffe9c400, 0xff705d00}},
    {"green", "Green", {0xff0c8426, 0xff73dd73, 0xff006e1c}},
    {"teal", "Teal", {0xff008073, 0xff00dec9, 0xff006b5f}},
    {"cyan", "Cyan", {0xff007e8d, 0xff00daf4, 0xff006876}},
    {"blue", "Blue", {0xff0074ca, 0xffa2c9ff, 0xff0060a8}},
    {"indigo", "Indigo", {0xff3949ab, 0xffbbc3ff, 0xff3c51cd}},
    {"purple", "Purple", {0xff7737d0, 0xffd6baff, 0xff7737d0}},
    {"pink", "Pink", {0xffc430ad, 0xffffc2eb, 0xffc430ad}},
};

/** Nothing when the system's isn't used. */
std::optional<Accent> systemInUse;

Accent accentOf(const QString& id) {
    for (const auto& preset : PRESETS) if (id == preset.id) return preset.accent;
    const auto system = systemAccent();
    systemInUse = system;
    return system == Accent {} ? PRESETS[0].accent : system;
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

Colors withAccent(Colors colors, const Accent& accent, bool dark) {
    colors.highlight = accent.base;
    // Some colours are too light for white letters.
    colors.highlightedText = qGray(accent.base) > 150 ? 0xff000000 : 0xffffffff;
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
    QMenuBar { background: @window; padding: 1px 6px; }
    QMenuBar::item { padding: 4px 10px; border-radius: 5px; background: transparent; }
    QMenuBar::item:selected { background: @hover; }
    QMenu { background: @window; border: 1px solid @line; border-radius: 7px; padding: 5px; }
    QMenu::item { padding: 6px 28px 6px 10px; border-radius: 5px; }
    QMenu::item:selected { background: @hover; }
    QMenu::item:disabled { color: @disabled; background: transparent; }
    QMenu::separator { height: 1px; background: @line; margin: 5px 8px; }
    QMenu::icon { padding-left: 8px; }
    QMenu::indicator { width: 14px; height: 14px; left: 8px; }

    QToolBar { background: @window; border: 0; border-bottom: 1px solid @line; padding: 2px 8px; spacing: 2px; }
    QToolButton { border: 0; border-radius: 6px; padding: 5px 8px; background: transparent; color: @text; }
    QToolBar QToolButton { min-width: 50px; padding: 8px 4px; }
    QToolButton:hover { background: @hover; }
    QToolButton:pressed, QToolButton:checked { background: @raised; }
    QToolButton:disabled { color: @disabled; }
    QToolButton::menu-indicator { image: none; }

    QListWidget#sidebar { background: @window; outline: 0; padding: 6px; }
    QListWidget#sidebar::item { padding: 4px 8px; border-radius: 6px; }
    QListWidget#sidebar::item:hover:enabled:!selected { background: @hover; }
    QListWidget#sidebar::item:selected { background: @highlight; color: @highlightedText; }
    QFrame#card { background: @window; border: 1px solid @line; border-radius: 12px; }
    QFrame#section { background: @base; border: 1px solid @line; border-radius: 10px; }
    QPushButton#tab { background: transparent; border: 1px solid transparent; padding: 6px 16px; }
    QPushButton#tab:hover { background: @hover; }
    QPushButton#tab:checked { background: @highlight; color: @highlightedText; }
    QPushButton#tab:focus { border-color: @accent; }
    QLabel#sizeText { background: @raised; border: 1px solid @line; border-radius: 6px; padding: 4px 8px; }
    QListWidget#folders { border: 1px solid @line; border-radius: 6px; padding: 4px; }
    QTreeWidget#files::item { padding: 3px 4px; }
    QListWidget#states { background: @window; outline: 0; }
    QSplitter::handle { background: @line; }
    QStatusBar { background: @window; color: @muted; border-top: 1px solid @line; }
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
    QComboBox QAbstractItemView { border: 1px solid @line; selection-background-color: @hover; selection-color: @text; }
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
    QScrollBar::handle { background: @hover; border-radius: 4px; margin: 2px; }
    QScrollBar::handle:vertical { min-height: 32px; }
    QScrollBar::handle:horizontal { min-width: 32px; }
    QScrollBar::handle:hover { background: @disabled; }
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
    return style.replace("@check", dark ? "check-dark" : "check-light");
}

/** A white picture, painted in the palette's colour of the moment. */
class TintedIcon : public QIconEngine {
public:
    explicit TintedIcon(const QString& file) : mask(file) {}

    void paint(QPainter* painter, const QRect& place, QIcon::Mode mode, QIcon::State state) override {
        const auto ratio = painter->device()->devicePixelRatio();
        painter->drawPixmap(place, scaledPixmap(place.size() * ratio, mode, state, ratio));
    }
    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override { return scaledPixmap(size, mode, state, 1); }
    /** [size]: in real pixels. */
    QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State, qreal ratio) override {
        auto image = mask.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_ARGB32_Premultiplied);
        const auto role = mode == QIcon::Selected ? QPalette::HighlightedText : QPalette::ButtonText;
        QPainter painter(&image);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(image.rect(), QApplication::palette().color(mode == QIcon::Disabled ? QPalette::Disabled : QPalette::Active, role));
        painter.end();
        auto result = QPixmap::fromImage(std::move(image));
        result.setDevicePixelRatio(ratio);
        return result;
    }
    QIconEngine* clone() const override { return new TintedIcon(*this); }

private:
    QImage mask;
};

/** The system draws the windows of menus and tooltips square: without its frame and background, the style's round corners show. */
class RoundPopups : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject* object, QEvent* event) override {
        if (event->type() == QEvent::Polish) {
            // The tooltips' class is Qt's own.
            auto* popup = qobject_cast<QMenu*>(object) != nullptr || object->inherits("QTipLabel") ? static_cast<QWidget*>(object) : nullptr;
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
    for (const auto& preset : PRESETS) colors.push_back({preset.id, preset.name, QColor::fromRgb(preset.accent.base)});
    return colors;
}

bool systemHasAccent() { return systemAccent() != Accent {}; }

void applyTheme(const Look& look) {
    const auto& theme = look.theme;
    auto* hints = QGuiApplication::styleHints();
    // Also the windows' title bars.
    if (theme == "dark") hints->setColorScheme(Qt::ColorScheme::Dark);
    else if (theme == "light") hints->setColorScheme(Qt::ColorScheme::Light);
    else hints->unsetColorScheme();
    // Some Linux desktops don't say.
    const bool dark = theme == "dark" || (theme != "light" && hints->colorScheme() != Qt::ColorScheme::Light);
    systemInUse.reset();
    const auto colors = withAccent(!dark ? LIGHT : look.pureBlack ? pureBlack(DARK) : DARK, accentOf(look.color), dark);
    QApplication::setPalette(paletteOf(colors));
    static auto* roundPopups = [] {
        auto* filter = new RoundPopups(qApp);
        qApp->installEventFilter(filter);
        return filter;
    }();
    Q_UNUSED(roundPopups)
    qApp->setStyleSheet(styleOf(colors, dark));
}

bool accentChanged() { return systemInUse && systemAccent() != *systemInUse; }

QIcon icon(const QString& name) { return QIcon(new TintedIcon(":/icons/" + name + ".png")); }

} // namespace app
