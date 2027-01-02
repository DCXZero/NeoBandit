// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "bigpages.h"

#include <QApplication>
#include <QDataStream>
#include <QClipboard>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QKeySequence>
#include <QFont>
#include <QFontDatabase>
#include <QImageReader>
#include <QKeyEvent>
#include <QPainter>
#include <QPalette>
#include <QRawFont>
#include <QStorageInfo>

#include <algorithm>

#include "controlspage.h"
#include "keys.h"
#include "mainwindow.h"
#include "saves/saves.h"
#include "loadingbar.h"
#include "texts.h"
#include "theme.h"
#include "platform_sdl.h"
#include "translate.h"

namespace catalog = lemuroid::catalog;
using bigscreen::Ui;

namespace app {

namespace {

constexpr int LISTENING_TIME = 8000;

QByteArray resourceFile(const QString& name) {
    QFile file(name);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

std::string_view viewOf(const QByteArray& bytes) { return {bytes.constData(), size_t(bytes.size())}; }

bigscreen::Fonts fonts() {
    static const auto medium = resourceFile(":/fonts/Inter-Medium.otf"), bold = resourceFile(":/fonts/Inter-SemiBold.otf"), symbols = resourceFile(":/fonts/symbols.ttf");
    return {viewOf(medium), viewOf(bold), viewOf(symbols)};
}

/** The file of a font of the system's that has these letters, made of the parts that drawing needs; empty if there's none. */
std::vector<uint8_t> fontWith(QFontDatabase::WritingSystem writing, const QString& letters) {
    const auto partsOf = [&letters](const QRawFont& font) {
        std::vector<std::pair<QByteArray, QByteArray>> parts;
        if (!font.isValid() || !std::ranges::all_of(letters, [&font](QChar letter) { return font.supportsCharacter(letter); })) return parts;
        for (const char* name : {"CFF ", "cmap", "glyf", "head", "hhea", "hmtx", "loca", "maxp"}) if (const auto part = font.fontTable(name); !part.isEmpty()) parts.emplace_back(name, part);
        const auto has = [&parts](const char* name) { return std::ranges::any_of(parts, [name](const auto& part) { return part.first == name; }); };
        if (!has("cmap") || !has("head") || !has("hhea") || !has("hmtx") || (!has("CFF ") && !(has("glyf") && has("loca")))) parts.clear();
        return parts;
    };
    auto parts = partsOf(QRawFont::fromFont(QFont(), writing));
    for (const auto& family : QFontDatabase::families(writing)) {
        if (!parts.empty()) break;
        parts = partsOf(QRawFont::fromFont(QFont(family), writing));
    }
    if (parts.empty()) return {};
    QByteArray file;
    QDataStream stream(&file, QIODevice::WriteOnly);
    const bool outlines = parts.front().first == "CFF ";
    stream << quint32(outlines ? 0x4f54544f : 0x00010000) << quint16(parts.size()) << quint16(0) << quint16(0) << quint16(0);
    auto at = quint32(12 + 16 * parts.size());
    for (const auto& [name, part] : parts) {
        stream.writeRawData(name.constData(), 4);
        stream << quint32(0) << at << quint32(part.size());
        at += quint32(part.size() + 3) & ~3u;
    }
    for (const auto& [name, part] : parts) {
        stream.writeRawData(part.constData(), int(part.size()));
        for (auto i = part.size(); i % 4 != 0; i++) stream << quint8(0);
    }
    return {file.begin(), file.end()};
}

bigscreen::Color colorOf(const QColor& color) { return bigscreen::solid(color.rgb() & 0xffffff); }

/** In the middle of a picture of this size, filling it or whole. */
bigscreen::Pixels pixelsOf(const QImage& image, unsigned width, unsigned height, bool fill) {
    if (image.isNull()) return {};
    const QSize size {int(width), int(height)};
    const auto scaled = image.convertToFormat(QImage::Format_ARGB32_Premultiplied).scaled(size, fill ? Qt::KeepAspectRatioByExpanding : Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QImage picture(size, QImage::Format_RGBA8888_Premultiplied);
    picture.fill(Qt::transparent);
    QPainter(&picture).drawImage((size.width() - scaled.width()) / 2, (size.height() - scaled.height()) / 2, scaled);
    bigscreen::Pixels pixels {width, height, std::vector<uint8_t>(size_t(width) * height * 4)};
    for (int y = 0; y < size.height(); y++) std::copy_n(picture.constScanLine(y), size_t(width) * 4, pixels.bytes.data() + size_t(y) * width * 4);
    return pixels;
}

/** Without the empty space around it, and as big to the eye as the others: wide ones aren't as high, nor square ones as wide, as what they're drawn in. */
bigscreen::Pixels systemPixels(const QImage& source, unsigned width, unsigned height) {
    constexpr double PART = 0.42;
    constexpr int SEEN = 20;
    const auto image = source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    QRect shape;
    for (int y = 0; y < image.height(); y++) {
        const auto* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 0; x < image.width(); x++) if (qAlpha(line[x]) > SEEN) shape |= QRect(x, y, 1, 1);
    }
    if (shape.isEmpty()) return {};
    const double scale = std::min({double(width) / shape.width(), double(height) / shape.height(), std::sqrt(PART * width * height / (double(shape.width()) * shape.height()))});
    const QSize size {std::max(1, int(shape.width() * scale)), std::max(1, int(shape.height() * scale))};
    QImage picture(int(width), int(height), QImage::Format_ARGB32_Premultiplied);
    picture.fill(Qt::transparent);
    QPainter(&picture).drawImage((picture.width() - size.width()) / 2, (picture.height() - size.height()) / 2,
                                 image.copy(shape).scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    return pixelsOf(picture, width, height, false);
}

} // namespace

struct Browsing {
    bigscreen::Surface surface;
    QString title;
    QStringList kinds;
    std::function<void(const QString&)> done;
    /** Pages there were before. */
    size_t left;
};

BigScreen::BigScreen(MainWindow& owner) : window(owner) {
    pool.setMaxThreadCount(2);
    pictures.setSingleShot(true);
    pictures.setInterval(120);
    connect(&pictures, &QTimer::timeout, this, [this] { window.player->withBigScreen([](Ui& ui) { ui.lookForPictures(); }); });
    listeningEnds.setSingleShot(true);
    listeningEnds.setInterval(LISTENING_TIME);
    connect(&listeningEnds, &QTimer::timeout, this, &BigScreen::endListening);
    connect(&window.covers, &Covers::ready, this, [this] { if (on && !pictures.isActive()) pictures.start(); });
    // Its page tells how it goes.
    connect(&window.drive, &Drive::changed, this, &BigScreen::refresh);
    connect(&window.drive, &Drive::progress, this, &BigScreen::refresh);
    connect(&window.drive, &Drive::finished, this, &BigScreen::refresh);
    connect(&window.drive, &Drive::linkEnded, this, &BigScreen::refresh);
}

BigScreen::~BigScreen() { pool.waitForDone(); }

// The UI

void BigScreen::start(const std::optional<bigscreen::Where>& place) {
    if (whole) return;
    whole = true;
    prepare();
    updateLibrary();
    std::vector<bigscreen::Category> categories {{tls("General"), "settings"}, {tls("Library"), "games"}, {tls("Video and sound"), "filter"}, {tls("Games"), "play"},
                                                 {tls("Controls"), "controls"}, {text("settings_category_advanced").toStdString(), "build"},
                                                 {tls("Help"), "help"}};
    window.player->withBigScreen([categories = std::move(categories)](Ui& ui) mutable { ui.setCategories(std::move(categories)); });
    if (place) window.player->withBigScreen([place = *place](Ui& ui) { ui.goTo(place); });
    else goToStart();
    updateViews();
    // The menu of a game that is running has a row for the other UI.
    refresh();
}

void BigScreen::goToStart() {
    window.player->withBigScreen([tab = bigscreen::Tab(window.settings.bigScreenTab())](Ui& ui) { ui.goTo({tab, {}, {}, {}}); });
}

/** Whether it's for everything or only for the menu. */
void BigScreen::prepare() {
    const bool before = std::exchange(on, true);
    sendGraphics();
    // A new one has none.
    if (!before) lettersFound.clear();
    updateLook();
    setActivity(activity, activityDone, activityAll);
}

void BigScreen::updateViews() {
    if (!whole) return;
    std::array<bigscreen::View, bigscreen::PLACES> views;
    for (size_t i = 0; i < views.size(); i++) views[i] = bigscreen::View(window.settings.bigScreenView(int(i)));
    window.player->withBigScreen([views](Ui& ui) { ui.setViews(views); });
}

void BigScreen::stop(bool stay) {
    if (!on) return;
    if (whole && stay) window.player->withBigScreen([this](Ui& ui) { run([this, place = ui.where()] { window.showPlace(place); }); });
    whole = false;
    // The menu stays open, now over the window's UI.
    if (window.playing) {
        levels(Surface::Settings).clear();
        refresh();
        return sendGraphics();
    }
    on = false;
    endListening();
    for (auto& each : stacks) each.clear();
    setup.reset();
    window.player->stopBigScreen();
}

void BigScreen::sendGraphics() {
    if (!on) return;
    BigScreenGraphics graphics {window.settings.graphicsApi(), window.settings.graphicsCard().toStdString(), 60};
    if (const auto* screen = window.screen(); screen != nullptr && screen->refreshRate() > 0) graphics.refreshRate = float(screen->refreshRate());
    window.player->startBigScreen(*this, fonts(), graphics, !whole);
}

void BigScreen::updateLook() {
    if (!on) return;
    const auto palette = QApplication::palette();
    bigscreen::Look look;
    const auto behind = palette.color(QPalette::Window), raised = palette.color(QPalette::AlternateBase), chosen = palette.color(QPalette::Highlight);
    look.dark = behind.lightness() < 128;
    const bool tints = window.settings.backgroundTint() && behind != Qt::black;
    look.window = colorOf(tints ? QColor::fromRgb(besideTint(behind.rgb())) : behind);
    look.raised = colorOf(tints ? QColor::fromRgb(besideTint(raised.rgb())) : raised);
    look.tint = tints ? colorOf(QColor::fromRgb(tintOf(behind.rgb(), chosen.rgb()))) : look.window;
    look.text = colorOf(palette.color(QPalette::Text));
    look.muted = colorOf(palette.color(QPalette::PlaceholderText));
    look.base = colorOf(chosen);
    look.onBase = colorOf(palette.color(QPalette::HighlightedText));
    look.accent = colorOf(palette.color(QPalette::Accent));
    const auto warning = warningColors();
    look.warning = colorOf(QColor::fromRgb(warning.fill));
    look.warningLine = colorOf(QColor::fromRgb(warning.line));
    look.warningText = colorOf(QColor::fromRgb(warning.text));
    const auto caution = warningColors(true);
    look.caution = colorOf(QColor::fromRgb(caution.fill));
    look.cautionLine = colorOf(QColor::fromRgb(caution.line));
    look.cautionText = colorOf(QColor::fromRgb(caution.text));
    window.player->withBigScreen([look](Ui& ui) { ui.setLook(look); });
}

void BigScreen::updateLibrary() {
    if (!whole) return;
    bigscreen::Library library;
    const auto& games = window.library.games();
    QHash<QString, int> places, counts;
    std::vector<int> recent;
    for (const auto& game : games) {
        const auto group = systemGroup(*game.system);
        const int place = int(library.games.size());
        places[game.path] = place;
        counts[group]++;
        if (isRecent(game)) recent.push_back(place);
        if (game.favorite) library.favorites.push_back(place);
        library.games.push_back({game.path.toStdString(), game.title.toStdString(), group.toStdString(), systemName(*game.system).toStdString(),
                                 playedTexts(game).join(" · ").toStdString(), (game.title + ' ' + game.usualTitle + ' ' + game.fileName).toLower().toStdString(), game.favorite});
    }
    std::ranges::stable_sort(recent, [&](int one, int other) { return games[size_t(one)].lastPlayed > games[size_t(other)].lastPlayed; });
    constexpr size_t MOST_IN_STRIP = 24;
    if (recent.size() > MOST_IN_STRIP) recent.resize(MOST_IN_STRIP);
    library.recent = std::move(recent);
    for (int i = 0; i < int(games.size()); i++) if (hasPlayTime(games[size_t(i)])) library.mostPlayed.push_back(i);
    std::ranges::stable_sort(library.mostPlayed, [&](int one, int other) { return games[size_t(one)].secondsPlayed > games[size_t(other)].secondsPlayed; });
    if (library.mostPlayed.size() > MOST_IN_STRIP) library.mostPlayed.resize(MOST_IN_STRIP);
    for (const auto& path : discoverGames(games, QDate::currentDate())) if (places.contains(path)) library.discover.push_back(places[path]);
    for (const auto& maker : systemsByMaker()) for (const auto* system : maker.systems) {
        const auto group = systemGroup(*system);
        if (const int count = counts.take(group); count > 0) library.systems.push_back({group.toStdString(), groupName(group).toStdString(), count});
    }
    if (window.library.scanning()) {
        library.empty = tls("Looking for games...");
    } else {
        // As in the window's UI.
        library.choose = tls("Choose your games folder...");
        const auto roms = QDir::toNativeSeparators(QString::fromStdString(window.data.roms())).toStdString();
        if (window.settings.gameFolders().isEmpty()) {
            library.emptyTitle = tls("Welcome to NeoBandit");
            library.empty = tls("Choose the folder with your games, or put them in this one:") + '\n' + roms;
        } else library.empty = tls("No games were found in your folders.");
    }
    findLetters();
    window.player->withBigScreen([library = std::move(library)](Ui& ui) mutable { ui.setLibrary(std::move(library)); });
}

void BigScreen::setActivity(const QString& text, int done, int all) {
    activity = text;
    activityDone = done;
    activityAll = all;
    if (!on) return;
    std::vector<std::string> longest;
    if (!text.isEmpty()) for (const auto& each : activityTexts()) longest.push_back(each.toStdString());
    window.player->withBigScreen([text = text.toStdString(), part = all > 0 ? float(done) / float(all) : -1, longest = std::move(longest)](Ui& ui) mutable {
        ui.setActivity(text, part, std::move(longest));
    });
}

void BigScreen::forgetCovers() {
    if (on) window.player->withBigScreen([](Ui& ui) { ui.forgetPictures("cover:"); ui.forgetPictures("hero:"); });
}

/** The letters that ours lack, from the system's own fonts: those of the language, and of the names of the games. */
void BigScreen::findLetters() {
    struct Writing {
        QFontDatabase::WritingSystem system;
        const char* language;
        /** Some that only a font for it has. Arabic's: as they look in words, which is how they're drawn. */
        QString letters;
        char16_t first, last;
    };
    static const std::vector<Writing> ALL = {
        {QFontDatabase::Japanese, "ja", "\u3042\u30a2\u8aad", 0x3040, 0x30ff}, {QFontDatabase::Korean, "ko", "\uac00\ud55c", 0xac00, 0xd7a3},
        {QFontDatabase::SimplifiedChinese, "zh-CN", "\u8bfb\u4e2d", 0, 0}, {QFontDatabase::TraditionalChinese, "zh-TW", "\u8b80\u4e2d", 0x4e00, 0x9fff},
        {QFontDatabase::Arabic, "ar", "\ufefb\ufee3\u061f", 0x600, 0x6ff}, {QFontDatabase::Hebrew, "he", "\u05d0\u05ea", 0x590, 0x5ff},
    };
    std::vector<Writing> wanted;
    QStringList titles {window.playingTitle};
    if (whole) for (const auto& game : window.library.games()) titles << game.title;
    const auto want = [&](const Writing& each) { if (!lettersFound.contains(each.system)) { lettersFound.insert(each.system); wanted.push_back(each); } };
    // The language's first: Chinese and Japanese write some letters in their own way.
    for (const auto& each : ALL) if (languageInUse() == each.language) want(each);
    for (const auto& each : ALL) {
        if (each.first != 0 && std::ranges::any_of(titles, [&](const QString& title) { return std::ranges::any_of(title, [&](QChar letter) { return letter >= each.first && letter <= each.last; }); })) want(each);
    }
    if (wanted.empty()) return;
    pool.start([this, wanted] {
        for (const auto& each : wanted) {
            auto font = fontWith(each.system, each.letters);
            if (font.empty()) {
                logLine("No font for " + QFontDatabase::writingSystemName(each.system).toStdString());
                continue;
            }
            QMetaObject::invokeMethod(this, [this, font = std::move(font)]() mutable {
                window.player->withBigScreen([font = std::move(font)](Ui& ui) mutable { ui.addLetters(std::move(font)); });
            });
        }
    });
}

bool BigScreen::takesInput() const { return on && (menuOpen() || (whole && !window.playing)); }

void BigScreen::key(const QKeyEvent& event) {
    using bigscreen::Button;
    if (listening) {
        if (event.isAutoRepeat()) return;
        const auto place = toSdl(event, true).key.scancode;
        if (event.key() == Qt::Key_Escape) endListening();
        else if (listening->gamepad.isEmpty() && place != SDL_SCANCODE_UNKNOWN && place != SDL_SCANCODE_LCTRL && place != SDL_SCANCODE_RCTRL &&
                 place != SDL_SCANCODE_LALT && place != SDL_SCANCODE_RALT) chooseButton(place);
        return;
    }
    if (event.matches(QKeySequence::Paste)) {
        if (event.isAutoRepeat()) return;
        return window.player->withBigScreen([text = QGuiApplication::clipboard()->text().toStdString()](Ui& ui) { ui.paste(text); });
    }
    // Those of the app's own menus and the system's.
    if ((event.modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) != 0 && (event.modifiers() & Qt::GroupSwitchModifier) == 0) return;
    if (event.key() == Qt::Key_F5) {
        if (event.isAutoRepeat() || window.playing) return;
        window.rescan();
        return toast(tl("Looking for games..."));
    }
    std::optional<Button> button;
    switch (event.key()) {
        case Qt::Key_Up: button = Button::Up; break;
        case Qt::Key_Down: button = Button::Down; break;
        case Qt::Key_Left: button = Button::Left; break;
        case Qt::Key_Right: button = Button::Right; break;
        case Qt::Key_Return: case Qt::Key_Enter: button = Button::Accept; break;
        case Qt::Key_Escape: button = Button::Back; break;
        case Qt::Key_Menu: button = Button::Options; break;
        case Qt::Key_Tab: button = Button::View; break;
        case Qt::Key_Backtab: button = Button::PreviousTab; break;
        case Qt::Key_PageUp: button = Button::PageUp; break;
        case Qt::Key_PageDown: button = Button::PageDown; break;
        case Qt::Key_F1: button = Button::Menu; break;
        default:
            // The keys of a game, by their place as in a game.
            switch (toSdl(event, true).key.scancode) {
                case SDL_SCANCODE_W: button = Button::Up; break;
                case SDL_SCANCODE_S: button = Button::Down; break;
                case SDL_SCANCODE_A: button = Button::Left; break;
                case SDL_SCANCODE_D: button = Button::Right; break;
                case SDL_SCANCODE_Z: button = Button::Accept; break;
                case SDL_SCANCODE_X: button = Button::Back; break;
                case SDL_SCANCODE_C: button = Button::Options; break;
                case SDL_SCANCODE_V: button = Button::Favorite; break;
                case SDL_SCANCODE_Q: button = Button::PreviousTab; break;
                case SDL_SCANCODE_E: button = Button::NextTab; break;
                default: break;
            }
    }
    // What opened it closes it too.
    const auto* action = window.keyboard.find(toSdl(event, true).key.scancode);
    if (!button && window.playing && action != nullptr && *action == Action::Menu) button = Button::Menu;
    const bool erases = event.key() == Qt::Key_Backspace;
    const auto text = event.text();
    const auto written = !text.isEmpty() && text.front().isPrint() ? text.toStdString() : std::string();
    // Held, only what moves goes on.
    const bool moves = button && *button <= Button::Right;
    if (event.isAutoRepeat() && !moves && !erases && written.empty()) return;
    window.player->withBigScreen([button, written, erases, again = event.isAutoRepeat() && !moves](Ui& ui) {
        ui.setButtons("keyboard");
        ui.key(button, written, erases, again);
    });
}

void BigScreen::toast(const QString& text) {
    if (on) window.player->withBigScreen([text = text.toStdString()](Ui& ui) { ui.toast(text); });
}

// Pages

void BigScreen::show(Surface surface) {
    if (!on) return;
    const auto& all = levels(surface);
    window.player->withBigScreen([surface, depth = int(all.size()), page = all.empty() ? Page() : all.back().make()](Ui& ui) mutable { ui.show(surface, depth, std::move(page)); });
    window.updateCursor();
}

void BigScreen::open(Surface surface, std::function<Page()> make, std::function<void()> back) {
    levels(surface).push_back({std::move(make), std::move(back), window.playing});
    show(surface);
}

void BigScreen::close(Surface surface, size_t left) {
    auto& all = levels(surface);
    if (all.size() <= left) return;
    all.resize(left);
    show(surface);
}

void BigScreen::goBack(Surface surface) {
    auto& all = levels(surface);
    if (all.empty()) return;
    if (const auto back = all.back().back) return back();
    // The settings always have their first page.
    if (surface != Surface::Settings || all.size() > 1) close(surface, all.size() - 1);
}

void BigScreen::refresh() {
    for (const auto surface : {Surface::Settings, Surface::Menu, Surface::Popup}) if (on && !levels(surface).empty()) show(surface);
}

void BigScreen::run(std::function<void()> what) { QMetaObject::invokeMethod(this, std::move(what), Qt::QueuedConnection); }
void BigScreen::back(Surface surface) { run([this, surface] { goBack(surface); }); }

void BigScreen::openCategory(int chosen) {
    run([this, chosen] {
        category = chosen;
        levels(Surface::Settings).clear();
        open(Surface::Settings, [this, chosen] { return categoryPage(chosen, Surface::Settings); });
        // They are the app's, not of a game that is running.
        levels(Surface::Settings).back().ofGame = false;
    });
}

void BigScreen::play(const std::string& path) {
    run([this, path = QString::fromStdString(path)] {
        if (window.playing) return;
        const auto* game = window.library.find(path);
        if (game != nullptr) window.openGame(path, game->system);
    });
}

void BigScreen::changeFavorite(const std::string& path) {
    run([this, path = QString::fromStdString(path)] {
        const auto* game = window.library.find(path);
        if (game == nullptr) return;
        const bool now = !game->favorite;
        window.library.setFavorite(path, now);
        toast(now ? tl("Added to favorites") : tl("Removed from favorites"));
    });
}

void BigScreen::setView(bigscreen::Place place, bigscreen::View view) {
    run([this, place, view] { window.settings.setBigScreenView(int(place), int(view)); });
}

void BigScreen::showExit() {
    run([this] {
        if (!levels(Surface::Popup).empty()) return;
        open(Surface::Popup, [this] {
            return Page {.title = tls("Exit"), .rows = {action(tl("Desktop UI"), [this] { window.setBigScreen(false); }, "fullscreen"),
                                                   action(tl("Close NeoBandit"), [this] {
                                                       close(Surface::Popup);
                                                       window.close();
                                                   }, "close")}};
        });
    });
}

void BigScreen::chooseGames() {
    run([this] {
        if (!levels(Surface::Popup).empty()) return;
        browse(Surface::Popup, tl("Choose your games folder"), {}, [this](const QString& folder) { window.addFolder(folder); });
    });
}

void BigScreen::showOptions(const std::string& path) {
    run([this, path = QString::fromStdString(path)] {
        if (window.library.find(path) != nullptr && levels(Surface::Popup).empty()) open(Surface::Popup, [this, path] { return optionsPage(path); });
    });
}

BigScreen::Page BigScreen::optionsPage(const QString& path) {
    const auto* found = window.library.find(path);
    if (found == nullptr) return {.title = tls("This game isn't there any more")};
    const auto game = *found;
    Page page {.title = game.title.toStdString(), .subtitle = systemName(*game.system).toStdString()};
    const auto item = [&](const QString& text, const QString& icon, std::function<void()> does) {
        page.rows.push_back(action(text, [this, does = std::move(does)] {
            close(Surface::Popup);
            does();
        }, icon));
    };
    item(tl("Play"), "play", [this, game] { window.openGame(game.path, game.system); });
    item(tl("Restart from the beginning"), "reset", [this, game] { window.openGame(game.path, game.system, true); });
    item(game.favorite ? tl("Remove from favorites") : tl("Add to favorites"), game.favorite ? "star-empty" : "star", [this, path] { changeFavorite(path.toStdString()); });
    item(text(game.hasOwnName() ? "game_context_menu_custom_name_dialog_title" : "game_context_menu_add_custom_name"), "list", [this, game] {
        constexpr size_t MOST = 120;
        window.player->withBigScreen([this, game](Ui& ui) {
            ui.askText(tl("Name of %1").arg(game.usualTitle).toStdString(), game.title.toStdString(), MOST, [this, path = game.path](const std::string& name) {
                window.library.setName(path, QString::fromStdString(name).trimmed());
            });
        });
    });
    if (game.hasOwnName()) item(text("game_context_menu_remove_custom_name"), "close", [this, path] { window.library.setName(path, {}); });
    item(text("game_context_menu_add_custom_artwork"), "covers", [this, game] {
        QStringList kinds;
        for (const auto& kind : QImageReader::supportedImageFormats()) kinds << QString::fromLatin1(kind);
        browse(Surface::Popup, tl("Artwork for %1").arg(game.title), kinds, [this, game](const QString& picture) {
            if (!window.covers.setOwn(game, picture)) return tell(tl("This picture can't be used:") + '\n' + QDir::toNativeSeparators(picture));
            window.player->withBigScreen([path = game.path.toStdString()](Ui& ui) {
                ui.forgetPictures("cover:" + path + '@');
                ui.forgetPictures("hero:" + path + '@');
            });
        });
    });
    if (window.covers.hasOwn(game)) item(text("game_context_menu_remove_custom_artwork"), "close", [this, game] {
        window.covers.removeOwn(game);
        window.player->withBigScreen([path = game.path.toStdString()](Ui& ui) {
            ui.forgetPictures("cover:" + path + '@');
            ui.forgetPictures("hero:" + path + '@');
        });
    });
    item(tl("Show in its folder"), "open", [path] { showInFolder(path); });
    item(text("game_context_menu_delete"), "delete", [this, path] { window.deleteGame(path); });
    page.rows.back().danger = true;
    return page;
}

void BigScreen::tell(const QString& text) {
    open(Surface::Popup, [this, text] {
        return Page {.title = text.toStdString(), .rows = {action("OK", [this] { goBack(Surface::Popup); })}, .dialog = true};
    });
    // Why a game ended is still to be read once it has.
    levels(Surface::Popup).back().ofGame = false;
}

void BigScreen::ask(const QString& title, const QString& text, const QString& does, std::function<void()> then, const QString& warning) {
    open(Surface::Popup, [this, title, text, does, then = std::move(then), warning] {
        Page page {.title = title.toStdString(), .subtitle = text.toStdString(), .dialog = true};
        if (!warning.isEmpty()) page.rows.push_back(note(warning, true));
        page.rows.push_back(action(tl("Cancel"), [this] { goBack(Surface::Popup); }));
        page.rows.push_back(action(does, [this, then] {
            goBack(Surface::Popup);
            then();
        }));
        page.rows.back().danger = true;
        return page;
    });
}

void BigScreen::wait(const QString& text, const QString& button, std::function<void()> does, bool counts) {
    // A button may be pressed when it's just over, with what it uses gone.
    waiting = std::make_shared<std::function<void()>>(std::move(does));
    const auto stop = [current = std::weak_ptr(waiting)] { if (const auto does = current.lock(); does && *does) (*does)(); };
    open(Surface::Popup, [text, button, stop, counts] {
        Page page {.title = text.toStdString(), .dialog = true, .busy = true, .counts = counts};
        if (!button.isNull()) page.rows.push_back(action(button, stop));
        return page;
    }, stop);
    levels(Surface::Popup).back().ofGame = false;
    levels(Surface::Popup).back().waits = true;
}

void BigScreen::endWait() {
    waiting.reset();
    // Something may have come over it.
    auto& all = levels(Surface::Popup);
    const auto itsLevel = std::ranges::find_if(all, &Level::waits);
    if (itsLevel == all.end()) return;
    all.erase(itsLevel);
    show(Surface::Popup);
}

// Rows

static std::string plain(const QString& text) { return text.toStdString(); }

BigScreen::Row BigScreen::heading(const QString& text) { return {.kind = Row::Kind::Heading, .text = plain(text)}; }
BigScreen::Row BigScreen::caution(const QString& text) {
    auto row = note(text, true);
    row.caution = true;
    return row;
}

BigScreen::Row BigScreen::note(const QString& text, bool warning) { return {.kind = Row::Kind::Note, .text = plain(text), .danger = warning}; }
BigScreen::Row BigScreen::action(const QString& text, std::function<void()> does, const QString& icon, const QString& value) {
    return {.text = plain(text), .value = plain(value), .icon = plain(icon), .does = std::move(does)};
}
BigScreen::Row BigScreen::link(const QString& text, std::function<void()> does, const QString& icon, const QString& value) {
    auto row = action(text, std::move(does), icon, value);
    row.more = true;
    return row;
}

BigScreen::Row BigScreen::toggle(Surface surface, const QString& text, bool now, std::function<void(bool)> set) {
    return {.kind = Row::Kind::Switch, .text = plain(text), .chosen = now, .set = [this, surface, set = std::move(set)](int chosen) {
        set(chosen != 0);
        show(surface);
    }};
}

BigScreen::Row BigScreen::slider(const QString& text, int now, std::function<void(int)> set) {
    return {.kind = Row::Kind::Slider, .text = plain(text), .chosen = now, .step = 10, .unit = " %", .set = std::move(set)};
}

BigScreen::Row BigScreen::hdQuality(bool used) {
    Row row {.kind = Row::Kind::Slider, .text = tls("HD mode quality"), .chosen = window.settings.hdQuality(), .most = int(hdQualities().size()) - 1, .disabled = !used};
    for (const auto& name : hdQualities()) row.choices.push_back({plain(name)});
    row.set = [this](int quality) {
        window.settings.setHdQuality(quality);
        window.updatePlay();
    };
    return row;
}

BigScreen::Row BigScreen::choice(Surface surface, const QString& text, const Choices& all, const QVariant& now, std::function<void(const QVariant&)> set) {
    Row row {.kind = Row::Kind::Choice, .text = plain(text)};
    std::vector<QVariant> values;
    for (const auto& [value, name] : all) {
        if (value == now) row.chosen = int(values.size());
        values.push_back(value);
        row.choices.push_back({plain(name)});
    }
    row.set = [this, surface, values = std::move(values), set = std::move(set)](int chosen) {
        set(values[size_t(chosen)]);
        show(surface);
    };
    return row;
}

// Files

void BigScreen::browse(Surface surface, const QString& title, const QStringList& kinds, std::function<void(const QString&)> done) {
    // A gamepad can't use the system's own window; for anything else it's the easiest.
    window.player->withBigScreen([this, surface, title, kinds, done = std::move(done)](Ui& ui) {
        run([this, surface, title, kinds, done, gamepad = ui.usesGamepad()] {
            // The game that the page was for may have ended.
            if (!on || (surface != Surface::Popup && levels(surface).empty())) return;
            gamepad ? browseHere(surface, title, kinds, done) : browseOutside(surface, title, kinds, done);
        });
    });
}

void BigScreen::browseOutside(Surface surface, const QString& title, const QStringList& kinds, const std::function<void(const QString&)>& done) {
    if (kinds.contains(FOLDERS)) {
        // The system's window has either.
        auto files = kinds;
        files.removeAll(FOLDERS);
        open(Surface::Popup, [this, surface, title, files, done] {
            const auto kind = [&](const QString& name, const QString& icon, const QStringList& chosen) {
                return action(name, [this, surface, title, chosen, done] {
                    goBack(Surface::Popup);
                    browseOutside(surface, title, chosen, done);
                }, icon);
            };
            return Page {.title = plain(title), .rows = {kind(tl("Folder"), "open", {}), kind(tl("ZIP files"), "list", files)}};
        });
        return;
    }
    QStringList patterns;
    for (const auto& kind : kinds) patterns << "*." + kind;
    const auto pages = levels(surface).size();
    const auto path = kinds.isEmpty() ? QFileDialog::getExistingDirectory(&window, title) : QFileDialog::getOpenFileName(&window, title, {}, title + " (" + patterns.join(' ') + ')');
    // Not if the game it was for ended meanwhile.
    if (!path.isEmpty() && on && levels(surface).size() >= pages) done(path);
}

void BigScreen::browseHere(Surface surface, const QString& title, const QStringList& kinds, std::function<void(const QString&)> done) {
    const auto how = std::make_shared<Browsing>(Browsing {surface, title, kinds, std::move(done), levels(surface).size()});
    open(surface, [this, how] {
        Page page {.title = plain(how->title)};
        const auto place = [&](const QString& name, const QString& folder) {
            if (folder.isEmpty() || !QDir(folder).exists()) return;
            page.rows.push_back(link(name, [this, folder, how] { browseIn(folder, how); }, "open", QDir::toNativeSeparators(folder)));
        };
        const auto standard = [](QStandardPaths::StandardLocation where) { return QStandardPaths::writableLocation(where); };
        place(tl("Home"), standard(QStandardPaths::HomeLocation));
        place(tl("Documents"), standard(QStandardPaths::DocumentsLocation));
        place(tl("Downloads"), standard(QStandardPaths::DownloadLocation));
        place(tl("Pictures"), standard(QStandardPaths::PicturesLocation));
        for (const auto& volume : QStorageInfo::mountedVolumes()) {
            const auto root = volume.rootPath();
#ifndef _WIN32
            // Linux has many that aren't disks.
            if (root != "/" && !root.startsWith("/media/") && !root.startsWith("/run/media/") && !root.startsWith("/mnt")) continue;
#endif
            if (volume.isValid() && volume.isReady()) place(volume.displayName() == root ? tl("Disk") : volume.displayName(), root);
        }
        return page;
    });
}

void BigScreen::browseIn(const QString& folder, const std::shared_ptr<Browsing>& how) {
    open(how->surface, [this, folder, how] {
        Page page {.title = plain(QDir::toNativeSeparators(folder)), .subtitle = plain(how->title)};
        const auto choose = [this, how](const QString& path) {
            return [this, how, path] {
                close(how->surface, how->left);
                how->done(path);
            };
        };
        if (how->kinds.isEmpty() || how->kinds.contains(FOLDERS)) page.rows.push_back(action(tl("Choose this folder"), choose(folder), "check-light"));
        if (how->kinds.isEmpty()) page.rows.push_back(action(tl("New folder"), [this, folder, how] {
            window.player->withBigScreen([this, folder, how](Ui& ui) {
                ui.askText(tls("New folder"), "", 100, [this, folder, how](const std::string& typed) { createFolder(folder, QString::fromStdString(typed).trimmed(), how); });
            });
        }, "new-folder"));
        const QDir place(folder);
        const auto up = QFileInfo(folder).path();
        if (up != folder) page.rows.push_back(link(tl("Up"), [this, up, how] { browseIn(up, how); }, "open"));
        for (const auto& name : place.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase | QDir::LocaleAware)) {
            page.rows.push_back(link(name, [this, path = place.filePath(name), how] { browseIn(path, how); }, "open"));
        }
        if (!how->kinds.isEmpty()) {
            QStringList patterns;
            for (const auto& kind : how->kinds) if (kind != FOLDERS) patterns << "*." + kind;
            for (const auto& name : place.entryList(patterns, QDir::Files, QDir::Name | QDir::IgnoreCase | QDir::LocaleAware)) page.rows.push_back(action(name, choose(place.filePath(name)), how->kinds.contains("png") ? "covers" : "list"));
        }
        return page;
    });
}

void BigScreen::createFolder(const QString& parent, const QString& name, const std::shared_ptr<Browsing>& how) {
    if (name.isEmpty() || !on || levels(how->surface).size() <= how->left) return;
    const QDir place(parent);
    const auto path = place.filePath(name);
    if (name.contains('/') || name.contains('\\') || name == "." || name == ".." || !(QFileInfo(path).isDir() || place.mkdir(name))) return tell(tl("The folder couldn't be created here."));
    browseIn(path, how);
}

// Pictures

void BigScreen::askPicture(const std::string& name, unsigned width, unsigned height) {
    run([this, name = QString::fromStdString(name), width, height] { findPicture(name, width, height); });
}

void BigScreen::give(const QString& name, unsigned width, unsigned height, bigscreen::Pixels pixels) {
    window.player->withBigScreen([name = name.toStdString(), width, height, pixels = std::move(pixels)](Ui& ui) mutable { ui.givePicture(name, width, height, std::move(pixels)); });
}

void BigScreen::findPicture(const QString& name, unsigned width, unsigned height) {
    if (!on) return;
    const auto kind = name.section(':', 0, 0), rest = name.section(':', 1);
    if (kind == "tint") {
        const auto colorAt = [&rest](int part) {
            const auto color = rest.section(':', part, part).toUInt();
            return qRgb(int(color & 0xff), int(color >> 8 & 0xff), int(color >> 16 & 0xff));
        };
        pool.start([this, name, width, height, from = colorAt(0), to = colorAt(1)] {
            auto pixels = pixelsOf(tintPicture({int(width), int(height)}, from, to), width, height, false);
            QMetaObject::invokeMethod(this, [this, name, width, height, pixels = std::move(pixels)]() mutable { give(name, width, height, std::move(pixels)); });
        });
        return;
    }
    QString file;
    QImage image;
    bool fill = false;
    if (name == "app") file = ":/app.png";
    else if (name == "loading") file = ":/loading.png";
    else if (kind == "about") {
        file = ":/about/" + rest + ".png";
        fill = true;
    }
    else if (kind == "setup") file = ":/setup/" + rest + ".png";
    else if (kind == "icon") file = ":/icons/" + rest + ".png";
    else if (kind == "button") {
        file = ":/buttons/" + rest.section('#', 0, 0) + ".png";
        if (rest.contains('#')) {
            const auto color = rest.section('#', 1).toUInt();
            image = buttonPicture(std::exchange(file, {}), qRgb(int(color & 0xff), int(color >> 8 & 0xff), int(color >> 16 & 0xff)));
        }
    }
    else if (kind == "gamepad") file = ":/gamepad/" + rest + ".png";
    else if (kind == "system") file = ":/systems/" + rest + ".png";
    // Its date makes it another picture when it changes.
    else if (kind == "state") file = rest.section('?', 0, -2);
    else if (kind == "cover" || kind == "hero") {
        fill = true;
        const auto* game = window.library.find(rest);
        if (game == nullptr) return give(name, width, height, {});
        if (kind == "hero") {
            const auto* core = catalog::findCore(game->system->cores.front().coreId);
            const auto preview = core != nullptr ? previewFile(QString::fromStdString(window.data.previews(core->coreName)) + '/' + game->fileName, Session::AUTOSAVE) : QString();
            if (QFileInfo::exists(preview)) file = preview;
        }
        // Null: it's on its way (see Covers::ready), or there's none.
        if (file.isEmpty()) image = window.covers.get(*game).toImage();
        if (file.isEmpty() && image.isNull()) return give(name, width, height, {});
    }
    pool.start([this, name, width, height, file, image, fill, system = kind == "system"] {
        const auto source = !file.isEmpty() ? QImage(file) : image;
        // The icons are only a shape: white, for the UI to color.
        auto pixels = system ? systemPixels(source, width, height) : pixelsOf(source, width, height, fill);
        QMetaObject::invokeMethod(this, [this, name, width, height, pixels = std::move(pixels)]() mutable { give(name, width, height, std::move(pixels)); });
    });
}

// The game's menu

void BigScreen::gameStarted() {
    if (!on) return;
    setup.reset();
    for (const auto surface : {Surface::Menu, Surface::Popup}) close(surface);
}

void BigScreen::gameStopped(const QString& file) {
    if (cheats) disconnect(cheats.get(), nullptr, this, nullptr);
    cheats.reset();
    fbneoCheats.clear();
    if (!on) return;
    for (const auto surface : {Surface::Menu, Surface::Popup}) {
        auto& all = levels(surface);
        if (std::erase_if(all, [](const Level& level) { return level.ofGame; }) > 0) show(surface);
    }
    if (listening) endListening();
    // The menu's went with the game.
    if (!whole) {
        for (auto& each : stacks) each.clear();
        on = false;
        // The whole UI may have ended just after the game.
        window.player->stopBigScreen();
        return;
    }
    sendGraphics();
    if (!file.isEmpty()) window.player->withBigScreen([path = file.toStdString()](Ui& ui) { ui.forgetPictures("hero:" + path + '@'); });
}

void BigScreen::showMenu() {
    if (!levels(Surface::Menu).empty()) return close(Surface::Menu);
    if (overGame()) open(Surface::Menu, [this] { return menuPage(); });
}

bool BigScreen::overGame() {
    if (!window.playing || window.playingSystem == nullptr) return false;
    closeMenu();
    prepare();
    findLetters();
    if (window.keysUsed) window.player->withBigScreen([](Ui& ui) { ui.setButtons("keyboard"); });
    return true;
}

void BigScreen::showStates(bool toLoad) { if (overGame()) openStates(toLoad); }
void BigScreen::askToReset() { if (overGame()) openReset(); }
void BigScreen::askToClose() { if (overGame()) openClose(); }

void BigScreen::askToOpen(const QString& path) {
    if (!overGame()) return;
    const bool kept = window.keepsPlace();
    ask(tl("Close game"), tl("Close %1?").arg(window.playingTitle) + (kept ? "\n\n" + window.closingText() : QString()), tl("Close"), [this, path] {
        closeMenu();
        window.openGame(path, nullptr, false, true);
    }, kept ? QString() : window.closingText());
}

void BigScreen::openStates(bool toLoad) { open(Surface::Menu, [this, toLoad] { return statesPage(toLoad); }); }

void BigScreen::openReset() {
    ask(tl("Restart"), {}, tl("Restart"), [this] {
        closeMenu();
        if (window.playing) window.player->reset();
    }, MainWindow::resettingText());
}

void BigScreen::openClose() {
    const bool kept = window.keepsPlace();
    ask(tl("Close game"), kept ? window.closingText() : QString(), tl("Close the game"), [this] {
        closeMenu();
        if (window.playing) window.player->closeGame();
    }, kept ? QString() : window.closingText());
}

void BigScreen::chooseSystem(const QString& path, const std::vector<const catalog::GameSystem*>& systems) {
    open(Surface::Popup, [this, path, systems] {
        Page page {.title = tls("Which system is this game for?"), .subtitle = QFileInfo(path).fileName().toStdString()};
        for (const auto* system : systems) page.rows.push_back(action(systemName(*system), [this, path, system] {
            close(Surface::Popup);
            window.openGame(path, system);
        }));
        return page;
    });
    // Of the one that couldn't start: it ends now.
    levels(Surface::Popup).back().ofGame = false;
    // It isn't starting after all.
    toast({});
}

void BigScreen::closeMenu() {
    // The next button pressed would be taken, with nothing saying so.
    if (listening) endListening();
    for (const auto surface : {Surface::Popup, Surface::Menu}) close(surface);
}

BigScreen::Page BigScreen::menuPage() {
    if (window.playingSystem == nullptr) return {};
    const auto& path = window.playingPath;
    QStringList about {systemName(*window.playingSystem)};
    if (const auto* game = window.library.find(path)) about << playedTexts(*game);
    Page page {.title = plain(window.playingTitle), .subtitle = about.join(" · ").toStdString(), .picture = path.isEmpty() ? "" : "cover:" + path.toStdString(),
               .otherPicture = "system:" + systemGroup(*window.playingSystem).toStdString()};
    constexpr auto MENU = Surface::Menu;
    // The game goes on.
    const auto then = [this](auto does) {
        return [this, does] {
            close(Surface::Menu);
            if (window.playing) does();
        };
    };
    const auto to = [this](Page (BigScreen::*make)()) { return [this, make] { open(Surface::Menu, [this, make] { return (this->*make)(); }); }; };
    auto& rows = page.rows;
    const auto withIcon = [](Row row, const char* icon) {
        row.icon = icon;
        return row;
    };
    // In a card each: what's done while playing, how it's seen and heard, and what's set.
    rows.push_back(action(tl("Resume"), then([this] { if (window.paused) window.setPaused(false); }), "play"));
    rows.push_back(action(tl("Restart"), [this] { openReset(); }, "reset"));
    rows.push_back(action(tl("Close game"), [this] { openClose(); }, "close"));
    if (window.playingSystem->cores.front().statesSupported) {
        rows.push_back(link(tl("Save state"), [this] { openStates(false); }, "save"));
        rows.push_back(link(tl("Load state"), [this] { openStates(true); }, "load"));
    }
    if (window.disks > 1) rows.push_back(action(tl("Disc"), [this] { open(Surface::Popup, [this] { return discsPage(); }); }, "disc", QString::number(window.disk + 1)));
    if (window.canFastForward) rows.push_back(withIcon(toggle(MENU, tl("Fast-forward"), window.fastForwardLocked, [this](bool now) { window.lockFastForward(now); }), "fast"));
    if (window.canFastForward) rows.push_back(withIcon(choice(MENU, tl("Fast-forward speed"), fastForwardSpeeds(), window.settings.fastForwardSpeed(), [this](const QVariant& speed) {
        window.settings.setFastForwardSpeed(speed.toInt());
        window.updatePlay();
    }), "fast"));
    rows.push_back(action(tl("Save a screenshot"), then([this] { window.player->saveScreenshot(); }), "camera"));
    rows.push_back(heading(""));
    QString filterName;
    for (const auto& [id, name] : videoFilters()) if (id == window.currentFilter()) filterName = name;
    rows.push_back(link(tl("Video filter"), to(&BigScreen::filterPage), "filter", filterName));
    rows.push_back(withIcon(slider(tl("Volume"), window.settings.volume(), [this](int volume) {
        window.settings.setVolume(volume);
        window.updatePlay();
    }), "sound"));
    rows.push_back(withIcon(toggle(MENU, tl("Mute"), window.muted, [this](bool now) { window.setMuted(now); }), "mute"));
    Choices fps;
    for (int i = 0; i < int(fpsModes().size()); i++) fps.emplace_back(i, fpsModes()[i]);
    rows.push_back(withIcon(choice(MENU, tl("Show FPS"), fps, window.settings.fpsMode(), [this](const QVariant& mode) { window.setFpsMode(mode.toInt()); }), "fps"));
    rows.push_back(heading(""));
    if (window.hasTouch && window.settings.touchControls()) rows.push_back(action(tl("Edit touch controls"), then([this] { window.editTouchControls(); }), "touch"));
    rows.push_back(link(tl("Controls"), [this] { open(Surface::Menu, [this] { return controlsPage(Surface::Menu); }); }, "controls"));
    rows.push_back(link(tl("Cheats"), [this] { openCheats(); }, "cheats"));
    if (hasCoreSettings(*window.playingSystem)) {
        rows.push_back(link(tl("Core settings"), [this, system = window.playingSystem] { open(Surface::Menu, [this, system] { return corePage(*system, Surface::Menu); }); }, "games"));
    }
    rows.push_back(action(whole ? tl("Desktop UI") : tl("Full screen UI"), then([this] { window.switchUi(); }), "fullscreen"));
    return page;
}

BigScreen::Row BigScreen::stateRow(const StateSlot& state, bool toLoad) {
    auto row = action(state.name, [this, toLoad, number = state.slot] {
        close(Surface::Menu);
        if (!window.playing) return;
        if (number >= 0) window.slot = number;
        toLoad ? window.player->loadState(number) : window.player->saveState(number);
    });
    row.detail = plain(state.when);
    row.picture = state.picture.isEmpty() ? state.used ? "used" : "none"
                                          : "state:" + plain(state.picture) + '?' + std::to_string(QFileInfo(state.picture).lastModified().toMSecsSinceEpoch());
    row.marked = state.slot == window.slot;
    row.disabled = !state.choosable;
    return row;
}

BigScreen::Page BigScreen::statesPage(bool toLoad) {
    if (window.playingSystem == nullptr) return {};
    Page page {.title = toLoad ? tls("Load state") : tls("Save state"), .subtitle = plain(window.playingTitle), .cards = true};
    for (const auto& state : window.stateSlots(toLoad)) {
        page.rows.push_back(stateRow(state, toLoad));
        if (page.start < 0 && !page.rows.back().disabled) page.start = int(page.rows.size()) - 1;
        if (state.earlier.empty()) continue;
        page.rows.push_back(link(tl("Earlier autosaves"), [this, earlier = state.earlier] {
            open(Surface::Menu, [this, earlier] {
                Page page {.title = tls("Earlier autosaves"), .subtitle = plain(window.playingTitle), .cards = true};
                for (const auto& each : earlier) {
                    page.rows.push_back(stateRow(each, true));
                    page.rows.back().disabled = false;
                }
                return page;
            });
        }, "load"));
    }
    return page;
}

BigScreen::Page BigScreen::filterPage() {
    Page page {.title = tls("Video filter"), .subtitle = plain(window.playingTitle), .clear = true};
    if (window.playingSystem == nullptr) return page;
    for (const auto& [id, name] : videoFilters()) {
        auto row = action(name, [this, id = id] {
            window.setFilter(id);
            show(Surface::Menu);
        });
        row.marked = id == window.currentFilter();
        if (row.marked) page.start = int(page.rows.size());
        page.rows.push_back(std::move(row));
    }
    page.rows.push_back(hdQuality(window.currentFilter() == "hd"));
    page.rows.push_back(caution(text("video_filter_warning")));
    const auto system = QString::fromStdString(window.playingSystem->dbName);
    page.rows.push_back(toggle(Surface::Menu, tl("&Only for %1").remove('&').arg(systemName(*window.playingSystem)), !window.settings.systemFilter(system).isEmpty(), [this, system](bool now) {
        // From the general one, or back to it.
        window.settings.setSystemFilter(system, now ? window.settings.filter() : QString());
        window.updatePlay();
    }));
    return page;
}

BigScreen::Page BigScreen::discsPage() {
    Page page {.title = tls("Disc"), .start = window.disk};
    for (int i = 0; i < window.disks; i++) {
        auto row = action(tl("Disc %1").arg(i + 1), [this, i] {
            closeMenu();
            window.player->changeDisk(i);
        });
        row.marked = i == window.disk;
        page.rows.push_back(std::move(row));
    }
    return page;
}

} // namespace app
