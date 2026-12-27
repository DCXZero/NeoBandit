// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "bigpages.h"

#include <QApplication>
#include <QDataStream>
#include <QClipboard>
#include <QDir>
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
#include "texts.h"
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
    static const auto medium = resourceFile(":/fonts/Inter-Medium.otf"), bold = resourceFile(":/fonts/Inter-SemiBold.otf");
    return {viewOf(medium), viewOf(bold)};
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

void BigScreen::start() {
    if (whole) return;
    whole = true;
    prepare();
    updateLibrary();
    std::vector<bigscreen::Category> categories {{tls("General"), "settings"}, {tls("Library"), "games"}, {tls("Video and sound"), "filter"}, {tls("Games"), "play"},
                                                 {tls("Controls"), "controls"}, {tls("Cloud saves"), "save"}, {tls("About"), "credits"}};
    window.player->withBigScreen([categories = std::move(categories)](Ui& ui) mutable { ui.setCategories(std::move(categories)); });
    window.player->withBigScreen([tab = bigscreen::Tab(window.settings.bigScreenTab())](Ui& ui) { ui.openTab(tab); });
    updateViews();
}

/** Whether it's for everything or only for the menu. */
void BigScreen::prepare() {
    const bool before = std::exchange(on, true);
    sendGraphics();
    // A new one has none.
    if (!before) lettersFound.clear();
    updateLook();
}

void BigScreen::updateViews() {
    if (!whole) return;
    std::array<bigscreen::View, bigscreen::PLACES> views;
    for (size_t i = 0; i < views.size(); i++) views[i] = bigscreen::View(window.settings.bigScreenView(int(i)));
    window.player->withBigScreen([views](Ui& ui) { ui.setViews(views); });
}

void BigScreen::stop() {
    if (!on) return;
    whole = false;
    // The menu stays open, now over the window's UI.
    if (window.playing) {
        levels(Surface::Settings).clear();
        return sendGraphics();
    }
    on = false;
    endListening();
    for (auto& each : stacks) each.clear();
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
    look.window = colorOf(palette.color(QPalette::Window));
    look.raised = colorOf(palette.color(QPalette::AlternateBase));
    look.text = colorOf(palette.color(QPalette::Text));
    look.muted = colorOf(palette.color(QPalette::PlaceholderText));
    look.base = colorOf(palette.color(QPalette::Highlight));
    look.onBase = colorOf(palette.color(QPalette::HighlightedText));
    look.accent = colorOf(palette.color(QPalette::Accent));
    look.dark = palette.color(QPalette::Window).lightness() < 128;
    look.glow = !window.settings.backgroundTint() || window.settings.theme() == "black" ? 0 : look.dark ? 0.3f : 0.2f;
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
    constexpr size_t MOST_RECENT = 24;
    if (recent.size() > MOST_RECENT) recent.resize(MOST_RECENT);
    library.recent = std::move(recent);
    for (const auto& path : discoverGames(games, QDate::currentDate())) if (places.contains(path)) library.discover.push_back(places[path]);
    for (const auto& maker : systemsByMaker()) for (const auto* system : maker.systems) {
        const auto group = systemGroup(*system);
        if (const int count = counts.take(group); count > 0) library.systems.push_back({group.toStdString(), groupName(group).toStdString(), count});
    }
    library.empty = window.library.scanning() ? tls("Looking for games...") :
                    window.settings.gameFolders().isEmpty() ? tls("Welcome to NeoBandit. Choose the folder with your games in Settings, Library.") :
                    tls("No games were found in your folders. You can add another one in Settings, Library.");
    findLetters();
    window.player->withBigScreen([library = std::move(library)](Ui& ui) mutable { ui.setLibrary(std::move(library)); });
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
            return Page {.title = tls("Exit"), .rows = {action(tl("Desktop version"), [this] { window.setBigScreen(false); }, "fullscreen"),
                                                   action(tl("Close NeoBandit"), [this] {
                                                       close(Surface::Popup);
                                                       window.close();
                                                   }, "close")}};
        });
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
    return page;
}

void BigScreen::tell(const QString& text) {
    open(Surface::Popup, [this, text] {
        return Page {.title = text.toStdString(), .rows = {action("OK", [this] { goBack(Surface::Popup); })}};
    });
    // Why a game ended is still to be read once it has.
    levels(Surface::Popup).back().ofGame = false;
}

void BigScreen::ask(const QString& title, const QString& text, const QString& does, std::function<void()> then) {
    open(Surface::Popup, [this, title, text, does, then = std::move(then)] {
        return surePage(title, text, does, [this, then] {
            goBack(Surface::Popup);
            then();
        });
    });
}

BigScreen::Page BigScreen::surePage(const QString& title, const QString& text, const QString& does, std::function<void()> then) {
    auto yes = action(does, std::move(then));
    yes.danger = true;
    // Whichever it's on.
    return {.title = title.toStdString(), .subtitle = text.toStdString(), .rows = {action(tl("Cancel"), [this] {
        goBack(!levels(Surface::Popup).empty() ? Surface::Popup : Surface::Menu);
    }), std::move(yes)}};
}

void BigScreen::wait(const QString& text, const QString& button, std::function<void()> does) {
    // A button may be pressed when it's just over, with what it uses gone.
    waiting = std::make_shared<std::function<void()>>(std::move(does));
    const auto stop = [current = std::weak_ptr(waiting)] { if (const auto does = current.lock(); does && *does) (*does)(); };
    open(Surface::Popup, [text, button, stop] {
        Page page {.title = text.toStdString()};
        if (!button.isNull()) page.rows.push_back(action(button, stop));
        return page;
    }, stop);
    levels(Surface::Popup).back().ofGame = false;
}

void BigScreen::endWait() {
    waiting.reset();
    // Something may have come over it.
    auto& all = levels(Surface::Popup);
    const auto itsLevel = std::ranges::find_if(all, [](const Level& level) { return level.back != nullptr; });
    if (itsLevel == all.end()) return;
    all.erase(itsLevel);
    show(Surface::Popup);
}

// Rows

static std::string plain(const QString& text) { return text.toStdString(); }

BigScreen::Row BigScreen::heading(const QString& text) { return {.kind = Row::Kind::Heading, .text = plain(text)}; }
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
    return {.kind = Row::Kind::Slider, .text = plain(text), .chosen = now, .step = 5, .unit = " %", .set = std::move(set)};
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
        if (how->kinds.isEmpty()) page.rows.push_back(action(tl("Choose this folder"), choose(folder), "check-light"));
        const QDir place(folder);
        const auto up = QFileInfo(folder).path();
        if (up != folder) page.rows.push_back(link(tl("Up"), [this, up, how] { browseIn(up, how); }, "open"));
        for (const auto& name : place.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase | QDir::LocaleAware)) {
            page.rows.push_back(link(name, [this, path = place.filePath(name), how] { browseIn(path, how); }, "open"));
        }
        if (!how->kinds.isEmpty()) {
            QStringList patterns;
            for (const auto& kind : how->kinds) patterns << "*." + kind;
            for (const auto& name : place.entryList(patterns, QDir::Files, QDir::Name | QDir::IgnoreCase | QDir::LocaleAware)) page.rows.push_back(action(name, choose(place.filePath(name)), "covers"));
        }
        return page;
    });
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
    QString file;
    QImage image;
    bool fill = false;
    if (name == "app") file = ":/app.png";
    else if (kind == "icon") file = ":/icons/" + rest + ".png";
    else if (kind == "button") file = ":/buttons/" + rest + ".png";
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
    pool.start([this, name, width, height, file, image, fill] {
        const auto source = !file.isEmpty() ? QImage(file) : image;
        // The icons are only a shape: white, for the UI to color.
        auto pixels = pixelsOf(source, width, height, fill);
        QMetaObject::invokeMethod(this, [this, name, width, height, pixels = std::move(pixels)]() mutable { give(name, width, height, std::move(pixels)); });
    });
}

// The game's menu

void BigScreen::gameStarted() {
    if (!on) return;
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
        return;
    }
    sendGraphics();
    if (!file.isEmpty()) window.player->withBigScreen([path = file.toStdString()](Ui& ui) { ui.forgetPictures("hero:" + path + '@'); });
}

void BigScreen::showMenu() {
    if (!window.playing || window.playingSystem == nullptr) return;
    if (!levels(Surface::Menu).empty()) return close(Surface::Menu);
    prepare();
    findLetters();
    if (window.keysUsed) window.player->withBigScreen([](Ui& ui) { ui.setButtons("keyboard"); });
    open(Surface::Menu, [this] { return menuPage(); });
}

void BigScreen::closeMenu() {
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
    // In each column, in the order of Android's menu.
    rows.push_back(action(tl("Resume"), then([this] { if (window.paused) window.setPaused(false); }), "play"));
    rows.push_back(link(tl("Save state"), [this] { open(Surface::Menu, [this] { return statesPage(false); }); }, "save"));
    rows.push_back(link(tl("Load state"), [this] { open(Surface::Menu, [this] { return statesPage(true); }); }, "load"));
    if (window.disks > 1) rows.push_back(link(tl("Disc"), to(&BigScreen::discsPage), "disc", QString::number(window.disk + 1)));
    rows.push_back(link(tl("Cheats"), [this] { showCheats(); }, "cheats"));
    rows.push_back(action(tl("Save a screenshot"), then([this] { window.player->saveScreenshot(); }), "camera"));
    if (window.canFastForward) rows.push_back(withIcon(toggle(MENU, tl("Fast-forward"), window.fastForwardLocked, [this](bool now) { window.lockFastForward(now); }), "fast"));
    rows.push_back(link(tl("Restart"), [this, then] {
        open(Surface::Menu, [this, then] { return surePage(tl("Restart"), MainWindow::resettingText(), tl("Restart"), then([this] { window.player->reset(); })); });
    }, "reset"));
    rows.push_back(link(tl("Close game"), [this, then] {
        open(Surface::Menu, [this, then] { return surePage(tl("Close game"), window.closingText(), tl("Close the game"), then([this] { window.player->closeGame(); })); });
    }, "close"));
    // Beside them: how it's seen, and what's set.
    const auto firstOnes = rows.size();
    QString filterName;
    for (const auto& [id, name] : videoFilters()) if (id == window.currentFilter()) filterName = name;
    rows.push_back(link(tl("Video filter"), to(&BigScreen::filterPage), "filter", filterName));
    if (window.currentFilter() == "hd") rows.push_back(link(tl("HD mode quality"), to(&BigScreen::qualityPage), "quality", hdQualities()[window.settings.hdQuality()]));
    rows.push_back(withIcon(slider(tl("Volume"), window.settings.volume(), [this](int volume) {
        window.settings.setVolume(volume);
        window.updatePlay();
    }), "sound"));
    rows.push_back(withIcon(toggle(MENU, tl("Mute"), window.muted, [this](bool now) { window.setMuted(now); }), "mute"));
    Choices fps;
    for (int i = 0; i < int(fpsModes().size()); i++) fps.emplace_back(i, fpsModes()[i]);
    rows.push_back(withIcon(choice(MENU, tl("Show FPS"), fps, window.settings.fpsMode(), [this](const QVariant& mode) { window.setFpsMode(mode.toInt()); }), "fps"));
    if (window.hasTouch && window.settings.touchControls()) rows.push_back(action(tl("Edit touch controls"), then([this] { window.editTouchControls(); }), "touch"));
    if (hasCoreSettings(*window.playingSystem)) {
        rows.push_back(link(tl("Core settings"), [this, system = window.playingSystem] { open(Surface::Menu, [this, system] { return corePage(*system, Surface::Menu); }); }, "games"));
    }
    rows.push_back(link(tl("Controls"), [this] { open(Surface::Menu, [this] { return controlsPage(Surface::Menu); }); }, "controls"));
    rows.push_back(link(tl("Settings"), [this] { open(Surface::Menu, [this] { return allSettingsPage(Surface::Menu); }); }, "settings"));
    rows.push_back(action(whole ? tl("Desktop version") : tl("Full screen UI"), then([this] { window.switchUi(); }), "fullscreen"));
    for (auto i = firstOnes; i < rows.size(); i++) rows[i].second = true;
    return page;
}

BigScreen::Row BigScreen::stateRow(const StateSlot& state, bool toLoad) {
    auto row = action(state.name, [this, toLoad, number = state.slot] {
        close(Surface::Menu);
        if (!window.playing) return;
        if (number >= 0) window.setSlot(number);
        toLoad ? window.player->loadState(number) : window.player->saveState(number);
    });
    row.detail = plain(state.when);
    row.picture = state.pictureFile.isEmpty() ? state.used ? "used" : "none"
                                              : "state:" + plain(state.pictureFile) + '?' + std::to_string(QFileInfo(state.pictureFile).lastModified().toMSecsSinceEpoch());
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
    for (const auto& [id, name] : videoFilters()) {
        auto row = action(name, [this, id = id] {
            window.setFilter(id);
            show(Surface::Menu);
        });
        row.marked = id == window.currentFilter();
        if (row.marked) page.start = int(page.rows.size());
        page.rows.push_back(std::move(row));
    }
    page.rows.push_back(note(text("video_filter_warning"), true));
    return page;
}

BigScreen::Page BigScreen::qualityPage() {
    Page page {.title = tls("HD mode quality"), .subtitle = plain(window.playingTitle), .start = window.settings.hdQuality(), .clear = true};
    for (int i = 0; i < int(hdQualities().size()); i++) {
        auto row = action(hdQualities()[i], [this, i] {
            window.settings.setHdQuality(i);
            window.updatePlay();
            show(Surface::Menu);
        });
        row.marked = i == window.settings.hdQuality();
        page.rows.push_back(std::move(row));
    }
    return page;
}

BigScreen::Page BigScreen::discsPage() {
    Page page {.title = tls("Disc"), .subtitle = plain(window.playingTitle), .start = window.disk};
    for (int i = 0; i < window.disks; i++) {
        auto row = action(tl("Disc %1").arg(i + 1), [this, i] {
            close(Surface::Menu);
            window.player->changeDisk(i);
        });
        row.marked = i == window.disk;
        page.rows.push_back(std::move(row));
    }
    return page;
}

// Cheats

void BigScreen::showCheats() {
    if (!window.playing || window.playingSystem == nullptr) return;
    const auto& core = window.playingSystem->cores.front().coreId;
    if (core == "FBNEO") {
        connect(window.player.get(), &Player::options, this, [this](const auto& variables, const auto& values) {
            fbneoCheats = variables;
            fbneoValues = values;
            cheatsReady = true;
            show(Surface::Menu);
        }, Qt::SingleShotConnection);
        cheatsReady = false;
        window.player->askOptions();
        return open(Surface::Menu, [this] { return fbneoPage(); });
    }
    if (!lemuroid::cheats::coreAppliesCheats(core)) return tell(tl("The core of %1 has no cheats.").arg(systemName(*window.playingSystem)));
    if (!cheats) {
        cheats = window.cheatsOfGame();
        cheatsReady = false;
        connect(cheats.get(), &CheatStore::loaded, this, [this] {
            cheatsReady = true;
            cheatsNews.clear();
            refresh();
        });
        connect(cheats.get(), &CheatStore::failed, this, [this](const QString& problem) { cheatsNews = problem; refresh(); });
        connect(cheats.get(), &CheatStore::restored, this, [this](int count) {
            toast(count == 0 ? tl("All of RetroArch's cheats are already here.") : count == 1 ? tl("Restored 1 cheat.") : tl("Restored %1 cheats.").arg(count));
            refresh();
        });
    }
    open(Surface::Menu, [this] { return cheatsPage(); });
    cheatsNews = tl("Looking for cheats...");
    cheats->load();
}

void BigScreen::sendCheats() {
    window.sendCheats(*cheats);
    show(Surface::Menu);
}

BigScreen::Page BigScreen::cheatsPage() {
    using lemuroid::cheats::sameCheat;
    Page page {.title = tls("Cheats"), .subtitle = plain(window.playingTitle), .optionsText = tls("Options")};
    if (!cheats) return page;
    if (!cheatsReady) {
        page.rows.push_back(note(cheatsNews));
        if (cheatsNews != tl("Looking for cheats...")) page.rows.push_back(action(tl("Try again"), [this] {
            cheatsNews = tl("Looking for cheats...");
            show(Surface::Menu);
            cheats->load();
        }));
        return page;
    }
    page.rows.push_back(note(text("cheats_warning"), true));
    page.rows.push_back(link(tl("Add cheat"), [this] { editCheat(std::nullopt); }));
    if (cheats->inDatabase()) page.rows.push_back(action(tl("Restore RetroArch cheats"), [this] { cheats->restore(); }));
    const auto& list = cheats->cheats();
    if (list.empty()) page.rows.push_back(note(tl("No cheats found for this game. You can add your own.")));
    const auto change = [this](CheatList now) {
        if (!cheats->change(std::move(now))) toast(tl("The cheats couldn't be saved. They'll be here until the game is closed."));
        // Deleted ones can't stay on.
        std::erase_if(window.cheatsOn, [this](const auto& cheat) { return std::ranges::none_of(cheats->cheats(), [&](const auto& other) { return sameCheat(other, cheat); }); });
        sendCheats();
    };
    for (const bool own : {true, false}) {
        CheatList section;
        for (const auto& cheat : list) if (cheat.custom == own) section.push_back(cheat);
        if (section.empty()) continue;
        std::ranges::stable_sort(section, [](const auto& a, const auto& b) { return a.pinned && !b.pinned; });
        page.rows.push_back(heading(own ? tl("Your cheats") : "RetroArch database"));
        for (const auto& cheat : section) {
            const bool isOn = std::ranges::any_of(window.cheatsOn, [&](const auto& other) { return sameCheat(other, cheat); });
            auto row = toggle(Surface::Menu, (cheat.pinned ? "★ " : "") + QString::fromStdString(cheat.description), isOn, [this, cheat](bool now) {
                if (!cheats) return;
                std::erase_if(window.cheatsOn, [&](const auto& other) { return sameCheat(other, cheat); });
                if (now) window.cheatsOn.push_back(cheat);
                window.sendCheats(*cheats);
            });
            row.options = [this, cheat, change] {
                open(Surface::Popup, [this, cheat, change] {
                    const auto item = [this](const QString& name, std::function<void()> does) {
                        return action(name, [this, does] {
                            close(Surface::Popup);
                            if (cheats) does();
                        });
                    };
                    Page page {.title = cheat.description};
                    page.rows.push_back(item(cheat.pinned ? tl("Unpin") : tl("Pin to top"), [this, cheat, change] { change(lemuroid::cheats::setPinned(cheats->cheats(), {cheat}, !cheat.pinned)); }));
                    page.rows.push_back(item(tl("Edit"), [this, cheat] { editCheat(cheat); }));
                    page.rows.push_back(item(tl("Delete"), [this, cheat, change] {
                        ask(tl("Delete"), tl("Delete \"%1\"?").arg(QString::fromStdString(cheat.description)) + '\n' + (cheat.custom ? tl("Cheats you added or imported can't be restored.") :
                                tl("Restore RetroArch cheats brings back the deleted ones.")), tl("Delete"), [this, cheat, change] { if (cheats) change(lemuroid::cheats::removeCheats(cheats->cheats(), {cheat})); });
                    }));
                    return page;
                });
            };
            page.rows.push_back(std::move(row));
        }
    }
    return page;
}

/** Its name, and then its code. Null: a new one. */
void BigScreen::editCheat(std::optional<lemuroid::cheats::Cheat> cheat) {
    namespace cheat_ = lemuroid::cheats;
    static constexpr size_t MOST_NAME = cheat_::MAX_DESCRIPTION_LENGTH, MOST_CODE = 4096;
    window.player->withBigScreen([this, cheat](Ui& ui) {
        ui.askText(tls("Name of the cheat"), cheat ? cheat->description : "", MOST_NAME, [this, cheat](const std::string& name) {
            window.player->withBigScreen([this, cheat, name](Ui& ui) {
                ui.askText(tls("Its code, with + between lines"), cheat ? cheat->code : "", std::max(MOST_CODE, cheat ? cheat->code.size() : 0), [this, cheat, name](const std::string& typed) {
                    if (!cheats) return;
                    auto lines = typed;
                    std::ranges::replace(lines, '+', '\n');
                    const auto code = cheat_::codeFromLines(lines);
                    if (code.empty() || !cheat_::isValidCode(code)) return tell(tl("Not a valid cheat code"));
                    auto edited = cheat.value_or(cheat_::Cheat {});
                    if (!cheat) edited.custom = true;
                    edited.code = code;
                    edited.description = cheat_::cleanDescription(name);
                    if (edited.description.empty()) edited.description = cheat_::codeLines(code).front();
                    auto list = cheats->cheats();
                    if (cheat) {
                        for (auto& each : window.cheatsOn) if (cheat_::sameCheat(each, *cheat)) each = edited;
                        list = cheat_::editCheat(list, *cheat, edited);
                    } else {
                        if (std::ranges::any_of(list, [&](const auto& other) { return cheat_::sameCheat(other, edited); })) return toast(tl("This cheat is already here."));
                        list.push_back(edited);
                    }
                    if (!cheats->change(std::move(list))) toast(tl("The cheats couldn't be saved. They'll be here until the game is closed."));
                    sendCheats();
                }, '+');
            });
        });
    });
}

BigScreen::Page BigScreen::fbneoPage() {
    namespace fbneo = lemuroid::cheats::fbneo;
    Page page {.title = tls("Cheats"), .subtitle = plain(window.playingTitle)};
    if (!cheatsReady) {
        page.rows.push_back(note(tl("Looking for cheats...")));
        return page;
    }
    const auto options = fbneo::parseOptions(fbneoCheats);
    page.rows.push_back(options.empty() ? note(tl("FBNeo has no cheats for this game, or they couldn't be downloaded when it started.")) : note(text("cheats_warning"), true));
    for (const auto& option : options) {
        auto now = option.values.front();
        for (const auto& value : fbneoValues) if (value.key == option.key && std::ranges::count(option.values, value.value) > 0) now = value.value;
        const auto set = [this, key = option.key](const std::string& value) {
            const auto known = std::ranges::find_if(fbneoValues, [&](const auto& each) { return each.key == key; });
            if (known != fbneoValues.end()) known->value = value;
            else fbneoValues.push_back({key, value});
            window.player->setOption("FBNEO", {key, value});
        };
        const auto name = QString::fromStdString(option.name);
        if (option.values.size() == 2) {
            page.rows.push_back(toggle(Surface::Menu, name, now == option.values[1], [set, values = option.values](bool isOn) { set(values[isOn ? 1 : 0]); }));
            continue;
        }
        Choices choices;
        for (const auto& value : option.values) choices.emplace_back(QString::fromStdString(value), QString::fromStdString(fbneo::label(value)));
        page.rows.push_back(choice(Surface::Menu, name, choices, QString::fromStdString(now), [set](const QVariant& value) { set(value.toString().toStdString()); }));
    }
    return page;
}

} // namespace app
