// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "ui.h"
#include "letters.h"
#include "notice.h"
#include "translate.h"

#include <algorithm>
#include <cmath>

namespace bigscreen {

using app::tls;

using namespace std::chrono_literals;

// Moving around.

bool Ui::Grid::move(int dx, int dy) {
    if (count == 0) return false;
    if (dx != 0 && page > 0) {
        const int before = focus;
        set(focus + dx * page);
        follow = true;
        return focus != before;
    }
    const int column = focus % columns;
    int to = focus + dx;
    if (dx < 0 && column == 0) return false;
    if (dx > 0 && (column == columns - 1 || to >= count)) return false;
    if (dy < 0 && (to -= columns) < 0) return false;
    if (dy > 0 && (to += columns) >= count) {
        // The last row may be shorter.
        if (focus / columns == (count - 1) / columns) return false;
        to = count - 1;
    }
    set(to);
    follow = true;
    return true;
}

void Ui::Grid::set(int to) {
    to = std::clamp(to, 0, std::max(0, count - 1));
    if (to == focus) return;
    last = focus;
    lastZoom = zoom;
    focus = to;
    zoom = 0;
}

void Ui::PageView::open(int newDepth, Page newPage) {
    const bool same = newDepth == depth && newPage.title == page.title && depth > 0;
    if (newDepth > depth && depth > 0) {
        earlier.resize(size_t(depth), -1);
        earlier[size_t(depth) - 1] = focus;
    }
    const bool earlierPage = newDepth > 0 && newDepth < depth && size_t(newDepth) <= earlier.size();
    // Until now there was only something to read.
    const bool stays = same && row() != nullptr;
    // A row that came or went above it doesn't move the focus to another one: in the setup's pages those are all at the top.
    const int moved = stays && page.setup ? int(newPage.rows.size()) - int(page.rows.size()) : 0;
    const int start = stays ? focus + moved : earlierPage ? earlier[size_t(newDepth) - 1] : newPage.start;
    if (depth > 0 && newDepth > 0 && newDepth != depth) entrance = {0, newDepth > depth ? 1.0f : -1.0f, 0};
    if (depth == 0 && newDepth > 0) opening = OPENING;
    if (depth > 0 && newDepth == depth && page.setup && newPage.setup && page.setup->step != newPage.setup->step) {
        auto old = std::make_shared<PageView>(*this);
        old->before.reset();
        before = std::move(old);
        gone = 0;
        entrance = {0, newPage.setup->step > page.setup->step ? 1.0f : -1.0f, 0};
    }
    page = std::move(newPage);
    depth = newDepth;
    const int count = int(page.rows.size());
    focus = std::clamp(start, 0, std::max(0, count - 1));
    for (int i = 0; i < count && !page.rows[size_t(focus)].canFocus(); i++) focus = (focus + 1) % count;
    if (!same) scroll = {};
    if (!same || places.size() != page.rows.size()) places.clear();
    follow = !same || (!stays && row() != nullptr);
}

Row* Ui::PageView::row() { return depth > 0 && focus >= 0 && size_t(focus) < page.rows.size() && page.rows[size_t(focus)].canFocus() ? &page.rows[size_t(focus)] : nullptr; }

/** One over the other. */
static bool inColumn(const Box& one, const Box& other) { return one.x < other.right() && other.x < one.right(); }

int Ui::PageView::next(int dy) const {
    // Not drawn yet.
    if (size_t(focus) >= places.size()) return -1;
    const auto& here = places[size_t(focus)];
    int found = -1;
    float least = 0;
    for (int i = 0; i < int(places.size()); i++) {
        const auto& place = places[size_t(i)];
        const float away = float(dy) * (place.y - here.y);
        if (away <= 0 || !page.rows[size_t(i)].canFocus() || (!page.cards && !inColumn(place, here))) continue;
        // The last line of pictures may be shorter: its closest one.
        const float far = away * 100 + std::abs(place.x - here.x);
        if (found < 0 || far < least) found = i, least = far;
    }
    return found;
}

void Ui::PageView::wrap(int dy) {
    int found = -1;
    for (int i = 0; i < int(places.size()); i++) {
        if (!page.rows[size_t(i)].canFocus() || (size_t(focus) < places.size() && !inColumn(places[size_t(i)], places[size_t(focus)]))) continue;
        if (found < 0 || float(dy) * (places[size_t(i)].y - places[size_t(found)].y) < 0) found = i;
    }
    if (found < 0) return;
    focus = found;
    follow = true;
}

bool Ui::PageView::aside(int dx) {
    if (dx == 0 || size_t(focus) >= places.size()) return false;
    const auto& here = places[size_t(focus)];
    int found = -1;
    float least = 0;
    for (int i = 0; i < int(places.size()); i++) {
        const auto& place = places[size_t(i)];
        const float away = float(dx) * (place.x - here.x), across = std::abs(place.y - here.y);
        if (away <= 0 || !page.rows[size_t(i)].canFocus() || (page.cards && across > 1)) continue;
        const float far = away + across * 100;
        if (found < 0 || far < least) found = i, least = far;
    }
    if (found < 0) return false;
    focus = found;
    return follow = true;
}

bool Ui::PageView::move(int dy) {
    if (const int to = next(dy); to >= 0) {
        focus = to;
        return follow = true;
    }
    // What's left are only texts to read.
    const float before = scroll.target;
    scroll.to(scroll.target + float(dy) * 120);
    return scroll.target != before;
}

// What it shows.

Ui::Ui(Host& host, const Fonts& fonts, bool rightToLeft) : host(host), canvas(fonts) { canvas.setMirrored(rightToLeft); }

void Ui::setLook(const Look& newLook) { look = newLook; changed = true; }
void Ui::setCategories(std::vector<Category> newOnes) { categories = std::move(newOnes); changed = true; }
void Ui::setViews(const std::array<View, PLACES>& newOnes) { views = newOnes; changed = true; }
void Ui::setInGame(bool now) { inGame = now; changed = true; }
void Ui::addLetters(std::vector<uint8_t> font) { canvas.addLetters(std::move(font)); changed = true; }

void Ui::setButtons(const std::string& style) {
    pointed = false;
    if (style == buttons) return;
    buttons = style;
    changed = true;
}

void Ui::setStatus(const std::string& newClock, int newBattery) {
    if (newClock == clock && newBattery == battery) return;
    clock = newClock;
    battery = newBattery;
    changed = true;
}

void Ui::setActivity(const std::string& text, float done, std::vector<std::string> longest) {
    if (text == activity && done == activityDone) return;
    activity = text;
    activityDone = done;
    activityLongest = std::move(longest);
    changed = true;
}

/** The focus stays on its game, wherever it is now. */
void Ui::stay(Grid& grid, const std::vector<int>& before, const std::vector<int>& after, const Library& old) {
    grid.count = int(after.size());
    const std::string path = size_t(grid.focus) < before.size() ? old.games[size_t(before[size_t(grid.focus)])].path : "";
    const auto same = std::ranges::find_if(after, [&](int each) { return library.games[size_t(each)].path == path; });
    grid.focus = same != after.end() ? int(same - after.begin()) : std::clamp(grid.focus, 0, std::max(0, grid.count - 1));
    grid.last = -1;
}

void Ui::setLibrary(Library newLibrary) {
    // Their places aren't those of before.
    hits.clear();
    areas.clear();
    held.reset();
    auto old = std::exchange(library, std::move(newLibrary));
    const std::string focusedSystem = size_t(systemsGrid.focus) < old.systems.size() ? old.systems[size_t(systemsGrid.focus)].id : "";

    const auto before = std::exchange(allGames, {});
    for (int i = 0; i < int(library.games.size()); i++) allGames.push_back(i);
    stay(allGrid, before, allGames, old);
    stay(favoritesGrid, old.favorites, library.favorites, old);

    auto oldStrips = std::exchange(strips, {});
    const std::string title = size_t(strip) < oldStrips.size() ? oldStrips[size_t(strip)].title : "";
    if (!library.recent.empty()) strips.push_back({Shelf::Recent, tls("Continue"), "", library.recent, true, {}});
    if (!library.favorites.empty()) strips.push_back({Shelf::Favorites, tls("Favorites"), "", library.favorites, false, {}});
    if (!library.mostPlayed.empty()) strips.push_back({Shelf::MostPlayed, tls("Most played"), "", library.mostPlayed, false, {}});
    if (!library.discover.empty()) strips.push_back({Shelf::Discover, tls("Discover"), tls("Games you haven't played, others each day"), library.discover, false, {}});
    strip = 0;
    for (int i = 0; i < int(strips.size()); i++) {
        auto& each = strips[size_t(i)];
        if (each.title == title) strip = i;
        const auto same = std::ranges::find(oldStrips, each.title, &Strip::title);
        if (same != oldStrips.end()) {
            each.grid = same->grid;
            stay(each.grid, same->games, each.games, old);
            // The game just played goes first.
            if (each.hero && each.games != same->games) each.grid = {};
        }
        each.grid.count = each.grid.columns = int(each.games.size());
    }
    followStrip = true;

    systemsGrid.count = int(library.systems.size());
    const auto now = std::ranges::find(library.systems, focusedSystem, &System::id);
    systemsGrid.focus = now != library.systems.end() ? int(now - library.systems.begin()) : 0;
    systemsGrid.last = -1;

    const auto oldGames = systemGames, oldFound = found;
    fillSystem();
    stay(systemGrid, oldGames, systemGames, old);
    if (!system.empty() && systemGames.empty()) system.clear();
    const int focus = foundGrid.focus;
    search();
    foundGrid.focus = focus;
    stay(foundGrid, oldFound, found, old);
    if (found.empty()) onResults = false;
    changed = true;
}

void Ui::fillSystem() {
    systemGames.clear();
    for (int i = 0; i < int(library.games.size()) && !system.empty(); i++) if (library.games[size_t(i)].system == system) systemGames.push_back(i);
    systemGrid.count = int(systemGames.size());
}

void Ui::showSystem(const std::string& id) {
    system = id;
    systemGrid = {};
    fillSystem();
}

static std::string lower(std::string text) {
    for (auto& each : text) if (each >= 'A' && each <= 'Z') each = char(each + 32);
    return text;
}

void Ui::search() {
    found.clear();
    // As the names are: with every language's small letters.
    const auto wanted = QString::fromStdString(searchKeys.typed).toLower().toStdString();
    for (int i = 0; i < int(library.games.size()); i++) if (library.games[size_t(i)].search.find(wanted) != std::string::npos) found.push_back(i);
    foundGrid = {};
    foundGrid.count = int(found.size());
}

void Ui::show(Surface surface, int depth, Page page) {
    auto& view = surface == Surface::Settings ? settings : surface == Surface::Menu ? menu : popup;
    const int before = view.depth;
    view.open(depth, std::move(page));
    // As their names are, one below another.
    if (surface == Surface::Settings) {
        const int last = std::exchange(pageCategory, category);
        if (last != category && before > 0) view.entrance = {0, 0, category > last ? 1.0f : -1.0f};
    }
    if (surface == Surface::Settings && (depth < 2 && before < 2) && !view.row()) onPage = false;
    if (depth != before) {
        // What the choices were for may be gone, and what's on the screen is of another page.
        picker = {};
        hits.clear();
    }
    if (depth == 0) view = {};
    // What was being written was for it.
    if (surface == Surface::Menu && depth == 0 && before > 0) asked.reset();
    changed = true;
}

void Ui::openTab(Tab to) {
    passing = false;
    if (tab == Tab::Settings && to != tab) onPage = false;
    if (to != tab || to != Tab::Systems) system.clear();
    tab = to;
    if (tab == Tab::Settings && settings.depth == 0) host.openCategory(category);
    changed = true;
}

void Ui::goTo(const Where& place) {
    openTab(place.tab);
    if (tab == Tab::Home) {
        const auto wanted = std::ranges::find(strips, place.shelf, &Strip::shelf);
        if (wanted != strips.end()) strip = int(wanted - strips.begin());
        followStrip = true;
    } else if (const auto wanted = std::ranges::find(library.systems, place.system, &System::id); tab == Tab::Systems && wanted != library.systems.end()) {
        systemsGrid.set(int(wanted - library.systems.begin()));
        systemsGrid.follow = true;
        showSystem(place.system);
    }
    if (tab == Tab::Search) waitAtSearch();
    auto* grid = gamesGrid();
    const auto* games = gamesShown();
    if (grid == nullptr) return;
    const auto game = std::ranges::find_if(*games, [&](int each) { return library.games[size_t(each)].path == place.game; });
    if (game == games->end()) return;
    onTabs = false;
    grid->set(int(game - games->begin()));
    grid->follow = true;
}

Where Ui::where() const {
    auto& self = const_cast<Ui&>(*this);
    Where place {tab, tab == Tab::Home && !strips.empty() ? strips[size_t(strip)].shelf : Shelf::None, tab == Tab::Systems ? system : std::string(), {}};
    const auto* grid = self.gamesGrid();
    const auto* games = self.gamesShown();
    if (grid != nullptr && size_t(grid->focus) < games->size()) place.game = library.games[size_t((*games)[size_t(grid->focus)])].path;
    return place;
}

void Ui::toast(const std::string& text) {
    const auto now = std::chrono::steady_clock::now();
    // One after another stays there.
    if (toastText.empty()) toastStart = now;
    toastText = text;
    toastEnd = now + app::timeToRead(text);
    changed = true;
}

void Ui::askText(const std::string& title, const std::string& text, size_t most, std::function<void(std::string)> done, char between) {
    asked = Asked {title, most, std::move(done), between, {}, OPENING};
    asked->keyboard.typed = text;
    changed = true;
}

bool Ui::isShown() const { return !inGame || menu.depth > 0 || popup.depth > 0 || asked; }

// The buttons.

Ui::Keyboard* Ui::writing() {
    if (asked) return &asked->keyboard;
    if (picker.depth > 0 || popup.depth > 0 || inGame || tab != Tab::Search || onResults || onTabs || library.games.empty()) return nullptr;
    return &searchKeys;
}

std::optional<Place> Ui::place() const {
    switch (tab) {
        case Tab::Home: return Place::Home;
        case Tab::Games: return Place::Games;
        case Tab::Favorites: return Place::Favorites;
        case Tab::Systems: return system.empty() ? Place::Systems : Place::SystemGames;
        case Tab::Search: return Place::Search;
        default: return std::nullopt;
    }
}

Ui::Grid* Ui::gamesGrid() {
    if (tab == Tab::Home) return strips.empty() ? nullptr : &strips[size_t(strip)].grid;
    if (tab == Tab::Games) return &allGrid;
    if (tab == Tab::Favorites) return &favoritesGrid;
    if (tab == Tab::Systems && !system.empty()) return &systemGrid;
    if (tab == Tab::Search && onResults) return &foundGrid;
    return nullptr;
}

std::vector<int>* Ui::gamesShown() {
    if (tab == Tab::Home) return strips.empty() ? nullptr : &strips[size_t(strip)].games;
    if (tab == Tab::Games) return &allGames;
    if (tab == Tab::Favorites) return &library.favorites;
    if (tab == Tab::Systems && !system.empty()) return &systemGames;
    if (tab == Tab::Search && onResults) return &found;
    return nullptr;
}

const Game* Ui::focused() const {
    if (onTabs || inGame || popup.depth > 0 || picker.depth > 0 || asked) return nullptr;
    auto& self = const_cast<Ui&>(*this);
    const auto* grid = self.gamesGrid();
    const auto* games = self.gamesShown();
    if (grid == nullptr || size_t(grid->focus) >= games->size()) return nullptr;
    return &library.games[size_t((*games)[size_t(grid->focus)])];
}

const Ui::PageView* Ui::pageShown() const { return inGame ? (menu.depth > 0 ? &menu : nullptr) : tab == Tab::Settings && settings.depth > 0 ? &settings : nullptr; }

std::string Ui::gamepadShown() const {
    const auto* view = pageShown();
    return view != nullptr && view->page.gamepad ? view->page.gamepad->id : std::string();
}

void Ui::setGamepad(const app::Controls::GamepadState& state) {
    if (state != gamepad) changed = true;
    gamepad = state;
    if (!testing) return;
    constexpr auto LONG = 1s;
    const auto now = std::chrono::steady_clock::now();
    if (!gamepad.down(SDL_GAMEPAD_BUTTON_EAST)) backHeld.reset();
    else if (!backHeld) backHeld = now;
    const auto* view = pageShown();
    // Without it, nothing could be held to leave.
    if (view == nullptr || !view->page.gamepad || !view->page.gamepad->connected || (backHeld && now - *backHeld > LONG)) {
        testing = false;
        changed = true;
    }
}

void Ui::testGamepad() {
    testing = !testing;
    backHeld.reset();
    changed = true;
}

void Ui::deviceUsed(const std::string& device) {
    if (device == lastDevice) return;
    lastDevice = device;
    changed = true;
}

void Ui::press(Button button) {
    changed = true;
    if (testing) {
        if (button == Button::Back || button == Button::Menu) testing = false;
        return;
    }
    switch (button) {
        case Button::Up: return move(0, -1);
        case Button::Down: return move(0, 1);
        case Button::Left: return move(canvas.isMirrored() ? 1 : -1, 0);
        case Button::Right: return move(canvas.isMirrored() ? -1 : 1, 0);
        case Button::Accept: return accept();
        case Button::Back: return back();
        default: break;
    }
    if (asked) {
        if (button == Button::Options) erase();
        else if (button == Button::Favorite) write(" ");
        else if (button == Button::Menu) finishText();
        return;
    }
    // Out of the menu, wherever in it.
    if (picker.depth > 0 && inGame && popup.depth == 0 && button == Button::Menu) picker = {};
    if (picker.depth > 0) return;
    if (popup.depth > 0 || inGame) {
        auto& view = popup.depth > 0 ? popup : menu;
        if (button == Button::Options && view.row() != nullptr && view.row()->options) host.run(view.row()->options);
        if (button == Button::Menu && popup.depth == 0) for (int i = menu.depth; i > 0; i--) host.back(Surface::Menu);
        return;
    }
    const auto* game = focused();
    switch (button) {
        case Button::Options:
            if (writing() != nullptr) erase();
            else if (game != nullptr) host.showOptions(game->path);
            else if (tab == Tab::Settings && onPage && settings.row() != nullptr && settings.row()->options) host.run(settings.row()->options);
            break;
        case Button::Favorite:
            if (writing() != nullptr) write(" ");
            else if (game != nullptr) host.changeFavorite(game->path);
            break;
        case Button::PreviousTab: return changeTab(canvas.isMirrored() ? 1 : -1);
        case Button::NextTab: return changeTab(canvas.isMirrored() ? -1 : 1);
        case Button::PageUp: return leap(-1);
        case Button::PageDown: return leap(1);
        case Button::View: return nextView();
        default: break;
    }
}

void Ui::key(std::optional<Button> button, const std::string& text, bool erases, bool held) {
    if (writing() != nullptr) {
        if (erases) return erase();
        if (!text.empty()) return write(text);
        if (button == Button::Accept && !held) {
            if (asked) return finishText();
            onResults = !found.empty();
            changed = true;
            return;
        }
        // Q and E are for writing.
        if (button == Button::View) button = Button::NextTab;
    }
    if (held) return;
    if (erases) button = Button::Back;
    if (button) press(*button);
}

void Ui::move(int dx, int dy) {
    if (asked) return moveKey(asked->keyboard, dx, dy, false);
    if (picker.depth > 0 || popup.depth > 0 || inGame) {
        auto& view = picker.depth > 0 ? picker : popup.depth > 0 ? popup : menu;
        // Around: what's last is as near as what's first.
        if (dy == 0) {
            const auto* row = view.row();
            if ((row != nullptr && row->kind == Row::Kind::Slider) || !view.aside(dx)) useRow(view, dx);
        } else if (!view.move(dy)) view.wrap(dy);
        return;
    }
    if (onTabs) {
        // From here they're walked one by one.
        passing = false;
        if (dx != 0) changeTab(dx);
        else if (dy > 0) onTabs = false;
        return;
    }
    switch (tab) {
        case Tab::Home:
            if (strips.empty()) onTabs = dy < 0;
            else if (dx != 0) strips[size_t(strip)].grid.move(dx, 0);
            else if (strip + dy < 0) onTabs = true;
            else if (dy != 0 && strip + dy < int(strips.size())) {
                strip += dy;
                strips[size_t(strip)].grid.zoom = 0;
                followStrip = true;
            }
            break;
        case Tab::Games:
            if (!allGrid.move(dx, dy) && dy < 0) onTabs = true;
            break;
        case Tab::Favorites:
            if (!favoritesGrid.move(dx, dy) && dy < 0) onTabs = true;
            break;
        case Tab::Systems: {
            auto& grid = system.empty() ? systemsGrid : systemGrid;
            if (!grid.move(dx, dy) && dy < 0) onTabs = true;
            break;
        }
        case Tab::Search:
            if (library.games.empty()) onTabs = dy < 0;
            else if (!onResults) moveKey(searchKeys, dx, dy, true);
            else if (!foundGrid.move(dx, dy)) {
                if (dx < 0) onResults = false;
                else if (dy < 0) onTabs = true;
            }
            break;
        case Tab::Settings:
            if (!onPage) {
                if (dx > 0) return accept();
                if (category + dy < 0) onTabs = true;
                else if (dy != 0 && category + dy < int(categories.size())) host.openCategory(category += dy);
            } else if (dy != 0) settings.move(dy);
            else if (dx < 0 && (settings.row() == nullptr || settings.row()->kind != Row::Kind::Slider || settings.row()->disabled)) back();
            else useRow(settings, dx);
            break;
    }
}

void Ui::useRow(PageView& view, int change) {
    auto* row = view.row();
    if (row == nullptr || row->disabled) return;
    switch (row->kind) {
        case Row::Kind::Action:
            if (change != 0 && !(change > 0 && row->more)) return;
            if (&view == &picker) return pick(view.focus);
            if (row->does) host.run(row->does);
            break;
        case Row::Kind::Switch:
            if (change != 0 && (change > 0) == (row->chosen != 0)) return;
            row->chosen = row->chosen == 0;
            host.run([set = row->set, on = row->chosen] { set(on); });
            break;
        case Row::Kind::Slider: slideTo(*row, row->chosen + change * row->step); break;
        case Row::Kind::Choice: {
            if (change != 0) return;
            picking = *row;
            Page page {.title = row->text};
            for (int i = 0; i < int(row->choices.size()); i++) {
                const auto& each = row->choices[size_t(i)];
                page.rows.push_back({.text = each.text, .detail = each.detail, .choices = {each}, .marked = i == row->chosen});
            }
            page.start = row->chosen;
            picker = {};
            picker.open(1, std::move(page));
            break;
        }
        default: break;
    }
}

void Ui::slideTo(Row& row, int number) {
    const int to = std::clamp(number, row.least, row.most);
    if (to == row.chosen) return;
    row.chosen = to;
    changed = true;
    host.run([set = row.set, to] { set(to); });
}

void Ui::pick(int choice) {
    picker = {};
    if (picking.set) host.run([set = picking.set, choice] { set(choice); });
}

void Ui::accept() {
    if (asked) return pressKey(asked->keyboard, false);
    if (picker.depth > 0) return useRow(picker, 0);
    if (popup.depth > 0) {
        // In the setup, the card that's already chosen goes on: Next is far from it.
        const auto* row = popup.row();
        if (popup.page.setup && row != nullptr && row->part == Row::Part::Card && row->marked) popup.focus = int(popup.page.rows.size()) - 1;
        return useRow(popup, 0);
    }
    if (inGame) return useRow(menu, 0);
    if (onTabs) {
        onTabs = false;
        return;
    }
    if (const auto* game = focused()) return host.play(game->path);
    if (tab != Tab::Settings && library.games.empty()) {
        if (!library.choose.empty()) host.chooseGames();
        return;
    }
    if (tab == Tab::Search) return pressKey(searchKeys, true);
    if (tab == Tab::Systems && size_t(systemsGrid.focus) < library.systems.size()) return showSystem(library.systems[size_t(systemsGrid.focus)].id);
    if (tab == Tab::Settings) {
        if (onPage) return useRow(settings, 0);
        onPage = settings.row() != nullptr;
    }
}

void Ui::back() {
    if (asked) {
        asked.reset();
        hits.clear();
    } else if (picker.depth > 0) picker = {};
    else if (popup.depth > 0) host.back(Surface::Popup);
    else if (inGame) host.back(Surface::Menu);
    else if (onTabs && passing) {
        onTabs = false;
        openTab(Tab::Home);
    } else if (onTabs) onTabs = false;
    else if (tab == Tab::Settings && onPage) {
        if (settings.depth > 1) host.back(Surface::Settings);
        else onPage = false;
    } else if (tab == Tab::Systems && !system.empty()) system.clear();
    else if (tab == Tab::Search && onResults) onResults = false;
    else if (tab != Tab::Home) openTab(Tab::Home);
    else host.showExit();
}

void Ui::changeTab(int by) {
    constexpr int TABS = 6;
    // Where the user was before passing by the search.
    if (passing) onTabs = false;
    openTab(Tab((int(tab) + by + TABS) % TABS));
    if (tab == Tab::Search) waitAtSearch();
}

void Ui::waitAtSearch() {
    if (onTabs || onResults) return;
    onTabs = passing = true;
}

void Ui::nextView() {
    const auto where = place();
    if (!where) return;
    const int kinds = *where == Place::Home || *where == Place::Systems ? 2 : 3;
    auto& view = views[size_t(*where)];
    view = View((int(view) + 1) % kinds);
    followStrip = true;
    for (auto& each : strips) each.grid.follow = true;
    for (auto* each : {&allGrid, &favoritesGrid, &systemGrid, &systemsGrid, &foundGrid}) each->follow = true;
    host.setView(*where, view);
}

/** To the games that start with another letter. */
void Ui::leap(int by) {
    auto* grid = gamesGrid();
    const auto* games = gamesShown();
    if (grid == nullptr || tab == Tab::Home || games->empty()) return;
    const auto letter = [&](int i) {
        const auto& title = library.games[size_t((*games)[size_t(i)])].title;
        const char first = title.empty() ? '#' : lower(title.substr(0, 1))[0];
        return first >= '0' && first <= '9' ? '#' : first;
    };
    int to = grid->focus;
    const int last = int(games->size()) - 1;
    // Back: to the first one of its letter, and then of the one before.
    if (by < 0 && to > 0 && letter(to - 1) != letter(to)) to--;
    if (by > 0) while (to < last && letter(to) == letter(grid->focus)) to++;
    else while (to > 0 && letter(to - 1) == letter(to)) to--;
    grid->set(to);
    grid->follow = true;
}

// Writing.

const std::vector<std::vector<Ui::Key>>& Ui::keysOf(const Keyboard& keyboard, bool search) {
    using Does = Key::Does;
    static const auto rows = [](std::initializer_list<const char*> texts, std::vector<std::vector<Key>> last) {
        std::vector<std::vector<Key>> all;
        for (const std::string_view text : texts) {
            auto& row = all.emplace_back();
            for (int i = 0; i < int(text.size()); i++) row.push_back({std::string(1, text[size_t(i)]), i, 1});
        }
        for (auto& each : last) all.push_back(std::move(each));
        return all;
    };
    static const std::vector<std::vector<Key>> TOOLS = {{{"Shift", 0, 2, Does::Shift}, {"!?#", 2, 2, Does::Symbols}, {tls("Space"), 4, 3, Does::Space}, {tls("Delete"), 7, 3, Does::Erase}},
                                                        {{tls("Cancel"), 0, 5, Does::Cancel}, {tls("Done"), 5, 5, Does::Done}}};
    static const auto SEARCH = rows({"1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm,.-"}, {{{tls("Space"), 0, 4, Does::Space}, {tls("Delete"), 4, 3, Does::Erase}, {tls("Clear"), 7, 3, Does::Clear}}});
    static const auto SMALL = rows({"1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm,.-"}, TOOLS);
    static const auto BIG = rows({"1234567890", "QWERTYUIOP", "ASDFGHJKL'", "ZXCVBNM,.-"}, TOOLS);
    static const auto SYMBOLS = rows({"!@#$%^&*()", "_+=/\\|~`:;", "[]{}<>\"'?-", "1234567890"}, TOOLS);
    return search ? SEARCH : keyboard.symbols ? SYMBOLS : keyboard.shift ? BIG : SMALL;
}

static int keyAt(const auto& row, int column) {
    int found = 0;
    for (int i = 0; i < int(row.size()); i++) if (row[size_t(i)].first <= column) found = i;
    return found;
}

void Ui::moveKey(Keyboard& keyboard, int dx, int dy, bool search) {
    const auto& rows = keysOf(keyboard, search);
    if (dy != 0) {
        const int to = keyboard.row + dy;
        if (to < 0 && search) onTabs = true;
        else keyboard.row = (to + int(rows.size())) % int(rows.size());
        return;
    }
    const auto& row = rows[size_t(keyboard.row)];
    // Its keys are never mirrored, but the results are at the other side.
    const int key = keyAt(row, keyboard.column) + (canvas.isMirrored() ? -dx : dx);
    if ((canvas.isMirrored() ? key < 0 : key >= int(row.size())) && search && !found.empty()) onResults = true;
    else keyboard.column = row[size_t((key + int(row.size())) % int(row.size()))].first;
}

void Ui::pressKey(Keyboard& keyboard, bool search) {
    const auto& row = keysOf(keyboard, search)[size_t(keyboard.row)];
    const auto key = row[size_t(keyAt(row, keyboard.column))];
    switch (key.does) {
        case Key::Does::Write:
            write(key.text);
            keyboard.shift = false;
            break;
        case Key::Does::Space: write(" "); break;
        case Key::Does::Erase: erase(); break;
        case Key::Does::Clear:
            keyboard.typed.clear();
            this->search();
            break;
        case Key::Does::Shift:
            keyboard.shift = !keyboard.shift;
            keyboard.symbols = false;
            break;
        case Key::Does::Symbols: keyboard.symbols = !keyboard.symbols; break;
        case Key::Does::Cancel: back(); break;
        case Key::Does::Done: finishText(); break;
    }
}

size_t Ui::mostLetters() const { return asked ? asked->most : 60; }

void Ui::paste(const std::string& text) {
    const auto* keyboard = writing();
    if (keyboard == nullptr) return;
    const auto typed = lettersIn(keyboard->typed);
    write(inOneLine(text, asked ? asked->between : ' ', mostLetters() - std::min(typed, mostLetters())));
}

void Ui::write(const std::string& text) {
    auto* keyboard = writing();
    if (keyboard == nullptr || text.empty() || lettersIn(keyboard->typed) + lettersIn(text) > mostLetters()) return;
    if (!asked && keyboard->typed.empty() && text == " ") return;
    keyboard->typed += text;
    if (!asked) search();
    changed = true;
}

void Ui::erase() {
    auto* keyboard = writing();
    if (keyboard == nullptr || keyboard->typed.empty()) return;
    // A whole letter: those after its first byte start with 10.
    while (keyboard->typed.size() > 1 && (keyboard->typed.back() & 0xc0) == 0x80) keyboard->typed.pop_back();
    keyboard->typed.pop_back();
    if (!asked) search();
    changed = true;
}

void Ui::finishText() {
    host.run([done = asked->done, text = asked->keyboard.typed] { done(text); });
    asked.reset();
    hits.clear();
    changed = true;
}

// The mouse and fingers.

void Ui::toUnits(float& x, float& y) const {
    x /= canvas.scale();
    y /= canvas.scale();
    if (canvas.isMirrored()) x = canvas.width() - x;
}

void Ui::hover(float x, float y) {
    if (held) return;
    toUnits(x, y);
    for (auto each = hits.rbegin(); each != hits.rend(); ++each) {
        if (!each->box.has(x, y)) continue;
        if (each->focus) {
            each->focus();
            changed = true;
        }
        return;
    }
}

void Ui::pointer(Pointer what, float x, float y) {
    toUnits(x, y);
    switch (what) {
        case Pointer::Down:
            pointed = true;
            held = Held {x, y, x, y};
            for (auto each = hits.rbegin(); each != hits.rend(); ++each) {
                if (!each->box.has(x, y)) continue;
                if (!each->slide) break;
                if (each->focus) each->focus();
                held->slide = each->slide;
                held->slide(x);
                break;
            }
            break;
        case Pointer::Move: {
            if (!held) return;
            if (held->slide) return held->slide(x);
            if (!held->dragged) {
                const float dx = x - held->x, dy = y - held->y;
                if (std::hypot(dx, dy) < 12) return;
                held->dragged = true;
                held->sideways = std::abs(dx) > std::abs(dy);
                for (const auto& each : areas) if (each.box.has(held->x, held->y) && each.sideways == held->sideways) held->glide = each.glide;
            }
            if (held->glide != nullptr) {
                auto& glide = *held->glide;
                glide.to(glide.target - (held->sideways ? x - held->lastX : y - held->lastY));
                glide.now = glide.target;
                changed = true;
            }
            held->lastX = x;
            held->lastY = y;
            break;
        }
        case Pointer::Up: {
            const auto was = std::exchange(held, std::nullopt);
            if (!was || was->dragged || was->slide) return;
            for (auto each = hits.rbegin(); each != hits.rend(); ++each) {
                if (!each->box.has(x, y)) continue;
                // They may change the list they are in.
                const auto hit = *each;
                changed = true;
                if (hit.focus) hit.focus();
                if (hit.does) hit.does();
                else if (hit.focus) press(Button::Accept);
                return;
            }
            break;
        }
        case Pointer::Cancel: held.reset(); break;
    }
}

void Ui::optionsAt(float x, float y) {
    held.reset();
    toUnits(x, y);
    for (auto each = hits.rbegin(); each != hits.rend(); ++each) {
        if (!each->box.has(x, y)) continue;
        if (!each->focus || each->does) return;
        each->focus();
        if (writing() == nullptr) press(Button::Options);
        return;
    }
}

void Ui::hold() {
    if (!held || held->dragged || held->slide || writing() != nullptr) return;
    for (auto each = hits.rbegin(); each != hits.rend(); ++each) {
        if (!each->box.has(held->x, held->y)) continue;
        if (!each->focus || each->does) return;
        each->focus();
        changed = true;
        // Without options, it's a slow tap.
        const auto all = hints();
        if (std::none_of(all.begin(), all.end(), [](const auto& hint) { return hint.first == "west"; })) return;
        held.reset();
        press(Button::Options);
        return;
    }
}

void Ui::wheel(float x, float y, float lines) {
    toUnits(x, y);
    for (auto each = areas.rbegin(); each != areas.rend(); ++each) {
        if (!each->box.has(x, y) || each->sideways) continue;
        each->glide->to(each->glide->target - lines * each->line);
        changed = true;
        return;
    }
}

} // namespace bigscreen
