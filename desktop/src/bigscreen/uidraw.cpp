// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include <algorithm>
#include <cmath>

#include <SDL3/SDL_scancode.h>

#include "bindings.h"
#include "loading/loading.h"
#include "ui.h"
#include "theme.h"
#include "translate.h"

namespace bigscreen {

using app::tl;
using app::tls;

using Side = Canvas::Text::Side;

namespace {

constexpr float MARGIN = 48, HEADER = 84, FOOTER = 52;
/** Between things in rows and columns: everywhere the same. */
constexpr float GAP = 16;
/** The corners: of what's in rows and columns, of what has them in it, and of what's small or inside. Pills and switches are round. */
constexpr float ROUND = 8, BIG_ROUND = ROUND + 4, SMALL_ROUND = ROUND - 3;
/** Of a tab, from the header: the middle of its title, and where what's under it starts, or without a title. */
constexpr float TITLE = 26, UNDER_TITLE = 54, TOP = 12;
/** Between a row's edge and what it has in it. */
constexpr float ROW_EDGE = 18;
/** For a line between rows. */
constexpr float LINE_ROOM = 15;
/** Of the game's menu: its top bar, the column over a clear picture, and how wide its pages are: most, those with long names or two columns, and with a gamepad's picture. */
constexpr float MENU_BAR = 100, MENU_SIDE = 400, MENU_USUAL = 760, MENU_WIDE = 1040, MENU_GAMEPAD = 1360;
/** Of a card with rows: around them, and between it and the next. */
constexpr float GROUP_EDGE = 6, GROUP_GAP = 12;
/** How much bigger its letters are than elsewhere, and the least room for it. */
constexpr float MENU_GROWS = 1.125f, MENU_ROOM = 640;
/** Letters of a game's menu in a small window: pixels of a unit at least, for each of the screen's density. */
constexpr float LEAST_SCALE = 1.13f;
/** In a warning's box: around its text, and its picture with the space after it. */
constexpr float WARNING_EDGE = 14, WARNING_ICON = 32;
/** The icons of a dialog's buttons. */
constexpr float BUTTON_ICON = 20, BUTTON_ICON_SPACE = 28;
/** Under a tile: its game's name, in one line or two, and system. */
constexpr float TEXTS = 46, NAME_LINE = 17, TWO_LINES = TEXTS + NAME_LINE;
/** About how wide the tiles are: they fill the row. */
constexpr float LARGE_TILE = 150, SMALL_TILE = 104;
constexpr float ZOOM = 0.04f;
/** The line around the focus: how far from it, and how thick. */
constexpr float RING_AWAY = 4, RING = 3;
/** Behind the FPS and the messages, and over all that waits: Tailwind CSS's neutral-950, mostly solid. On light, what waits is under the page's color. */
constexpr Color LAYER = faded(solid(0x0a0a0a), 0.9f), LIGHT_LAYER = faded(solid(0xf3f3f3), 0.9f);
/** The loading bar in small places. */
constexpr float BAR_WIDE = 48, BAR_HIGH = 5;
constexpr Color SHADE = 0x99000000, STAR = solid(0xfbbf24), RED = solid(0xf87171), DARK_RED = solid(0xdc2626);

/** [turn]: 0 to 1, around the wheel of colors. */
Color colorOf(float turn, float saturation, float lightness) {
    const auto part = [&](float n) {
        const float k = std::fmod(n + turn * 12, 12.0f);
        return uint32_t(255 * (lightness - saturation * std::min(lightness, 1 - lightness) * std::max(-1.0f, std::min({k - 3, 9 - k, 1.0f}))));
    };
    return solid(part(0) << 16 | part(8) << 8 | part(4));
}

float hueOf(const std::string& text) {
    uint32_t sum = 2166136261;
    for (const char each : text) sum = (sum ^ uint8_t(each)) * 16777619;
    return float(sum % 360) / 360;
}

/** How many columns this wide, or a little more, fill [room], and how wide they are then: whole pixels. */
std::pair<int, float> columnsOf(float room, float least, float scale) {
    const int columns = std::max(1, int((room + GAP) / (least + GAP)));
    return {columns, std::floor((room - GAP * float(columns - 1)) / float(columns) * scale) / scale};
}

/** Where a column starts: at whole pixels, and the last one ends where the room does. */
float columnAt(int column, int columns, float wide, float room, float scale) {
    return columns < 2 ? 0 : std::round((room - wide) * float(column) / float(columns - 1) * scale) / scale;
}

/** The scroll that shows this row with the one before whole over it, or none where the first ones fit with it. [top]: over the first one. */
float scrollTo(int row, float top, float cell, float room) {
    return row == 0 || (row == 1 && top + 2 * cell - GAP <= room) ? 0 : top + float(row - 1) * cell - GAP;
}

/** How far down it goes: the last rows show whole, from the same place as with scrollTo(). */
float mostScroll(int rows, float top, float cell, float room) {
    const float over = top + float(rows) * cell - room;
    return over <= 0 ? 0 : top - GAP + std::max(0.0f, std::ceil((over - top + GAP) / cell)) * cell;
}

std::string countOf(size_t games) { return games == 1 ? tls("1 game") : tl("%1 games").arg(games).toStdString(); }

} // namespace

// Common parts.

void Ui::glide(Glide& glide) {
    glide.target = std::clamp(glide.target, 0.0f, std::max(0.0f, glide.most));
    if (std::abs(glide.target - glide.now) < 0.4f) glide.now = glide.target;
    else {
        glide.now += (glide.target - glide.now) * (1 - std::exp(-step * 16));
        moving = true;
    }
}

void Ui::animate(Grid& grid) {
    constexpr float SPEED = 7;
    if (grid.zoom < 1) {
        grid.zoom = std::min(1.0f, grid.zoom + step * SPEED);
        moving = true;
    }
    if (grid.last >= 0) {
        grid.lastZoom -= step * SPEED;
        if (grid.lastZoom <= 0) grid.last = -1;
        moving = true;
    }
}

void Ui::entering(Entrance& entrance, const std::function<void()>& draws) {
    if (entrance.part >= 1) return draws();
    constexpr float FAR = 36;
    entrance.part = std::min(1.0f, entrance.part + step * entrance.speed);
    const float there = eased(entrance.part);
    const int mark = canvas.mark();
    draws();
    canvas.moveSince(mark, entrance.dx * FAR * (1 - there), entrance.dy * FAR * (1 - there), there);
    moving = true;
}

void Ui::hit(const Box& box, std::function<void()> focus, std::function<void()> does) { hits.push_back({box, std::move(focus), std::move(does)}); }
void Ui::scrolls(const Box& box, Glide& glide, bool sideways, float line) { areas.push_back({box, &glide, sideways, line}); }

void Ui::outline(const Box& box, float round, float opacity) { canvas.outline(box.grown(RING_AWAY), faded(look.accent, opacity), round + RING_AWAY, RING); }

float Ui::drawPicture(const std::string& name, const Box& box, Color tint, float round, std::pair<float, float> size) {
    const auto width = unsigned(std::lround((size.first > 0 ? size.first : box.w) * canvas.scale()));
    const auto height = unsigned(std::lround((size.second > 0 ? size.second : box.h) * canvas.scale()));
    if (width == 0 || height == 0) return 0;
    const auto key = name + '@' + std::to_string(width) + 'x' + std::to_string(height);
    auto found = pictures.find(key);
    // Not for each of the sizes that a window goes through.
    if (found == pictures.end() && resizing <= 0) found = pictures.try_emplace(key).first;
    if (found != pictures.end()) {
        found->second.used = frame;
        if (!std::exchange(found->second.asked, true)) host.askPicture(name, width, height);
    }
    // draw() makes the texture before the next frame.
    if (found == pictures.end() || !found->second.picture) {
        // Until then, the one of the last size.
        const auto last = lastSizes.find(name);
        const auto other = last == lastSizes.end() ? pictures.end() : pictures.find(last->second);
        if (other == pictures.end() || !other->second.picture) return 0;
        const auto& instead = *other->second.picture;
        if (std::abs(float(instead.width * height) / float(instead.height * width) - 1) > 0.05f) return 0;
        other->second.used = frame;
        // It has nothing to appear from.
        if (found != pictures.end()) found->second.opacity = other->second.opacity;
        canvas.picture(instead, box, faded(tint, other->second.opacity), round);
        return other->second.opacity;
    }
    auto& shown = found->second;
    if (!name.starts_with("tint:")) lastSizes[name] = key;
    // The buttons' and icons' come with their text.
    const bool atOnce = name.starts_with("icon:") || name == "loading" || name.starts_with("button:") || name.starts_with("tint:");
    if (shown.opacity < 1) {
        shown.opacity = atOnce ? 1 : std::min(1.0f, shown.opacity + step * 6);
        moving = true;
    }
    canvas.picture(*shown.picture, box, faded(tint, shown.opacity), round);
    return shown.opacity;
}

void Ui::drawLoadingBar(const Box& bar, float done) {
    namespace loading = lemuroid::loading;
    auto now = loading::at(loadingTime);
    if (done >= 0) now.left = 0, now.right = std::min(done, 1.0f);
    const auto first = solid(look.dark ? loading::CYAN : loading::CYAN_ON_LIGHT), last = solid(loading::PURPLE);
    canvas.pill(bar, bar, soft(0.11f), soft(0.11f));
    if (done == 0) return;
    const Box light {bar.x + bar.w * now.left, bar.y, std::max(bar.h, bar.w * (now.right - now.left)), bar.h};
    for (int i = loading::GLOWS - 1; i >= 0; i--) {
        const auto glow = loading::glow(i, !look.dark);
        canvas.pill(light.grown(glow.away * bar.h), bar, faded(first, glow.opacity), faded(last, glow.opacity));
    }
    canvas.pill(light, bar, first, last);
    // As if it was made of glass.
    canvas.shine({light.x + bar.h * 0.12f, light.y + bar.h * 0.08f, light.w - bar.h * 0.24f, bar.h * 0.44f}, 0.65f, 0.13f);
    moving |= done < 0;
}

void Ui::drawLoading(const Box& box, float done) {
    namespace loading = lemuroid::loading;
    const auto now = loading::at(loadingTime);
    const float size = box.w, x = box.x + size * now.headX, y = box.y + size * now.headY;
    const int mark = canvas.mark();
    if (drawPicture("loading", {x, y, size, size * loading::HEAD_HIGH}) > 0) {
        for (const float eye : {loading::LEFT_EYE, loading::RIGHT_EYE}) {
            const float wide = size * loading::EYE_WIDE, high = size * loading::EYE_HIGH * now.eyesOpen;
            const Box place {x + size * (eye + now.eyesX) - wide, y + size * (loading::EYE_TOP + now.eyesY) - high, 2 * wide, 2 * high};
            canvas.pill(place, place, WHITE, WHITE);
        }
    }
    canvas.turnSince(mark, x + size * loading::TURN_X, y + size * loading::TURN_Y, now.turn);
    drawLoadingBar({box.x, box.y + size * (loading::HEAD_HIGH + loading::GAP), size, size * loading::BAR_HIGH}, done);
}

void Ui::givePicture(const std::string& name, unsigned width, unsigned height, Pixels pixels) {
    const auto found = pictures.find(name + '@' + std::to_string(width) + 'x' + std::to_string(height));
    if (found == pictures.end()) return;
    auto& shown = found->second;
    shown.none = pixels.bytes.empty();
    shown.pixels = std::move(pixels);
    changed = true;
}

void Ui::lookForPictures() {
    for (auto& [name, shown] : pictures) if (shown.none) shown.asked = shown.none = false;
    changed = true;
}

void Ui::forgetPictures(const std::string& start) {
    std::erase_if(pictures, [&](const auto& each) { return each.first.starts_with(start); });
    changed = true;
}

void Ui::freePictures() {
    constexpr size_t MOST = 128 << 20;
    const auto sizeOf = [](const Shown& shown) { return shown.picture ? size_t(shown.picture->width) * shown.picture->height * 4 : 0; };
    size_t all = 0;
    for (const auto& [name, shown] : pictures) all += sizeOf(shown);
    while (all > MOST) {
        auto oldest = pictures.end();
        for (auto each = pictures.begin(); each != pictures.end(); ++each) {
            if (each->second.picture && each->second.used + 1 < frame && (oldest == pictures.end() || each->second.used < oldest->second.used)) oldest = each;
        }
        if (oldest == pictures.end()) return;
        all -= sizeOf(oldest->second);
        pictures.erase(oldest);
    }
}

void Ui::forgetGraphics() {
    pictures.clear();
    lastSizes.clear();
    canvas.forget();
    changed = true;
}

std::string Ui::keyOf(const std::string& button) {
    const bool writes = writing() != nullptr;
    if (button == "south") return app::keyName(SDL_SCANCODE_RETURN);
    if (button == "east") return app::keyName(SDL_SCANCODE_ESCAPE);
    if (button == "west") return app::keyName(writes ? SDL_SCANCODE_BACKSPACE : SDL_SCANCODE_C);
    if (button == "north") return app::keyName(SDL_SCANCODE_V);
    if (button == "back") return app::keyName(SDL_SCANCODE_TAB);
    // Letters are for writing.
    if (button == "left_shoulder") return writes ? std::string() : app::keyName(SDL_SCANCODE_Q);
    if (button == "right_shoulder") return app::keyName(writes ? SDL_SCANCODE_TAB : SDL_SCANCODE_E);
    return {};
}

float Ui::drawGlyph(const std::string& button, float x, float middle, float high, Color color) {
    if (buttons != "keyboard") {
        // Its white parts in this color: they can't be seen on a light window.
        drawPicture("button:" + buttons + '/' + button + (color == WHITE ? std::string() : '#' + std::to_string(color & 0xffffff)), {x, middle - high / 2, high, high});
        return high;
    }
    const auto text = keyOf(button);
    if (text.empty()) return high;
    const float wide = std::max(high, canvas.widthOf(text, 13, true) + 14);
    canvas.fill({x, middle - high / 2, wide, high}, faded(color, 0.16f), SMALL_ROUND);
    canvas.text(x + wide / 2, middle, text, {.size = 13, .color = color, .bold = true, .side = Side::Center});
    return wide;
}

void Ui::drawTitle(float x, float y, const std::string& title, const std::string& detail) {
    const float wide = canvas.text(x, y, title, {.size = 20, .color = look.text, .bold = true, .most = 700});
    canvas.text(x + wide + 14, y + 1, detail, {.size = 15, .color = look.muted, .most = 500});
}

void Ui::drawNothing(const Box& area, const std::string& text) {
    const float wide = std::min(620.0f, area.w - 80), high = canvas.heightOf(text, wide, 18);
    canvas.paragraph(area.x + (area.w - wide) / 2, area.y + (area.h - high) / 2, wide, text, 18, look.muted, false, true);
}

void Ui::drawNoGames(const Box& area) {
    if (library.choose.empty()) return drawNothing(area, library.empty);
    constexpr float BIG = 26, TEXT = 18, SPACE = 14, BUTTON = 48;
    const float wide = std::min(720.0f, area.w - 80), x = area.x + (area.w - wide) / 2;
    const float title = library.emptyTitle.empty() ? 0 : canvas.heightOf(library.emptyTitle, wide, BIG, true) + SPACE;
    float y = area.y + (area.h - title - canvas.heightOf(library.empty, wide, TEXT) - 2 * SPACE - BUTTON) / 2;
    if (title > 0) canvas.paragraph(x, y, wide, library.emptyTitle, BIG, look.text, true, true);
    y += title;
    y += canvas.paragraph(x, y, wide, library.empty, TEXT, look.muted, false, true) + 2 * SPACE;
    const float across = std::min(wide, canvas.widthOf(library.choose, 17, true) + 56);
    const Box button {area.x + (area.w - across) / 2, y, across, BUTTON};
    canvas.fill(button, look.base, BUTTON / 2);
    canvas.text(button.x + across / 2, y + BUTTON / 2, library.choose, {.size = 17, .color = look.onBase, .bold = true, .side = Side::Center, .most = across - 32});
    if (!onTabs) outline(button, BUTTON / 2);
    hit(button, [this] { onTabs = false; });
}

// Games.

void Ui::drawArtwork(const Game& game, const Box& box, float size, float round) {
    // Its colors are always the same.
    const float turn = hueOf(game.system) + hueOf(game.title) * 0.15f;
    const auto cover = "cover:" + game.path;
    const auto key = cover + '@' + std::to_string(std::lround(size * canvas.scale())) + 'x' + std::to_string(std::lround(size * canvas.scale()));
    const auto there = pictures.find(key);
    if (there == pictures.end() || there->second.opacity < 1) {
        canvas.blend(box, colorOf(turn, 0.45f, 0.42f), colorOf(turn + 0.11f, 0.5f, 0.16f), round);
        const float wide = box.w * 0.6f, high = box.h * 0.48f;
        drawPicture("system:" + game.system, {box.x + (box.w - wide) / 2, box.y + box.h * 0.17f, wide, high}, WHITE, 0, {size * 0.6f, size * 0.48f});
        const float letters = std::max(12.0f, size * 0.085f);
        canvas.text(box.x + box.w / 2, box.bottom() - letters * 1.25f, game.title, {.size = letters, .bold = true, .side = Side::Center, .most = box.w - 16});
    }
    drawPicture(cover, box, WHITE, round, {size, size});
}

void Ui::drawTile(const Game& game, const Box& box, float zoom, bool focus, int nameLines) {
    const auto art = box.grown(box.w * ZOOM / 2 * eased(zoom));
    drawArtwork(game, art, box.w, ROUND);
    if (game.favorite) {
        const float size = std::max(16.0f, box.w * 0.13f);
        canvas.circle(art.right() - size * 0.85f, art.y + size * 0.85f, size * 0.7f, 0x90000000);
        drawIcon("star", {art.right() - size * 1.35f, art.y + size * 0.35f, size, size}, STAR);
    }
    if (focus) outline(art, ROUND, eased(zoom));
    const bool small = box.w < 130;
    const float size = small ? 13 : 14;
    const int lines = canvas.fewLines(box.x, box.bottom() + 12.5f, box.w, game.title, size, look.text, true, nameLines);
    canvas.text(box.x, box.bottom() + 21 + float(lines) * NAME_LINE, game.systemName, {.size = small ? 12.0f : 13.0f, .color = look.muted, .most = box.w});
}

void Ui::drawHero(const Game& game, const Box& box, float zoom, bool focus) {
    const auto big = box.grown(box.h * ZOOM / 4 * eased(zoom));
    canvas.blend(big, colorOf(hueOf(game.system), 0.45f, 0.32f), colorOf(hueOf(game.system) + 0.11f, 0.5f, 0.12f), ROUND);
    drawPicture("hero:" + game.path, big, WHITE, ROUND, {box.w, box.h});
    canvas.across(big, 0xe0000000, 0.1f, ROUND);
    const float x = box.x + 22, most = box.w - 44;
    canvas.text(x, box.bottom() - 108, game.title, {.size = 25, .bold = true, .most = most});
    canvas.text(x, box.bottom() - 78, game.systemName + (game.played.empty() ? "" : " · " + game.played), {.size = 15, .color = solid(0xcccccc), .most = most});
    const float wide = canvas.widthOf(tls("Continue"), 16, true) + 56;
    canvas.fill({x, box.bottom() - 56, wide, 36}, focus ? look.base : 0x2affffff, 18);
    drawIcon("play", {x + 13, box.bottom() - 49, 22, 22}, focus ? look.onBase : WHITE);
    canvas.text(x + 40, box.bottom() - 38, tls("Continue"), {.size = 16, .color = focus ? look.onBase : WHITE, .bold = true});
    if (focus) outline(big, ROUND, eased(zoom));
}

void Ui::drawTiles(const Box& area, Grid& grid, const std::vector<int>& games, float least, float top, bool active) {
    grid.page = 0;
    const float room = area.w - 2 * MARGIN, scale = canvas.scale();
    const auto [columns, size] = columnsOf(room, least, scale);
    grid.columns = columns;
    const float cell = size + TWO_LINES + GAP;
    const int rows = (int(games.size()) + columns - 1) / columns;
    grid.scroll.most = mostScroll(rows, top, cell, area.h);
    if (std::exchange(grid.follow, false)) grid.scroll.to(scrollTo(grid.focus / columns, top, cell, area.h));
    glide(grid.scroll);
    animate(grid);
    scrolls(area, grid.scroll, false, cell / 2);
    const float start = area.y + top - grid.scroll.now;
    const auto boxOf = [&, columns = columns, size = size](int i) {
        return Box {area.x + MARGIN + columnAt(i % columns, columns, size, room, scale), std::round((start + float(i / columns) * cell) * scale) / scale, size, size};
    };
    const int first = std::max(0, int((area.y - start - 10) / cell)) * grid.columns, last = std::min(int(games.size()), (int((area.bottom() - start + 10) / cell) + 1) * grid.columns);
    for (int i = first; i < last; i++) {
        const bool focus = active && i == grid.focus;
        if (focus) continue;
        const auto box = boxOf(i);
        drawTile(library.games[size_t(games[size_t(i)])], box, i == grid.last ? grid.lastZoom : 0, false, 2);
        hit({box.x, box.y, box.w, box.h + TWO_LINES}, [this, &grid, i] {
            onTabs = false;
            if (&grid == &foundGrid) onResults = true;
            grid.set(i);
        });
    }
    // Over its neighbours.
    if (active && grid.focus >= first && grid.focus < last) {
        const auto box = boxOf(grid.focus);
        drawTile(library.games[size_t(games[size_t(grid.focus)])], box, grid.zoom, true, 2);
        hit({box.x, box.y, box.w, box.h + TWO_LINES}, [this] { onTabs = false; });
    }
    // What the next buttons show.
    if (!moving) for (int i = last; i < std::min(int(games.size()), last + grid.columns); i++) {
        const auto pixels = unsigned(std::lround(size * canvas.scale()));
        const auto& path = library.games[size_t(games[size_t(i)])].path;
        auto& shown = pictures["cover:" + path + '@' + std::to_string(pixels) + 'x' + std::to_string(pixels)];
        if (!std::exchange(shown.asked, true)) host.askPicture("cover:" + path, pixels, pixels);
    }
}

void Ui::drawList(const Box& area, Grid& grid, const std::vector<int>& games, bool withArtwork, bool active) {
    constexpr float LEAST_ROW = 56, BESIDE = 32, TEXTS_UNDER = 92, BAR = 4;
    grid.columns = 1;
    // Whole rows: none is cut below.
    const int fit = std::max(1, int(area.h / LEAST_ROW));
    const float high = area.h / float(fit);
    // One less than those that show: the last one is still there after it.
    grid.page = std::max(1, fit - 1);
    const float size = withArtwork ? std::floor(std::min(area.h - TEXTS_UNDER, area.w * 0.4f) * canvas.scale()) / canvas.scale() : 0;
    const float wide = area.w - (withArtwork ? size + BESIDE : 0) - GAP;
    const Box rows {area.x, area.y, wide, area.h};
    grid.scroll.most = float(games.size()) * high - area.h;
    if (std::exchange(grid.follow, false)) grid.scroll.to(float(grid.focus - fit / 2) * high);
    glide(grid.scroll);
    grid.zoom = 1;
    grid.last = -1;
    scrolls(rows, grid.scroll, false, high);
    canvas.clip(rows);
    const int first = std::max(0, int(grid.scroll.now / high)), last = std::min(int(games.size()), int((grid.scroll.now + area.h) / high) + 1);
    for (int i = first; i < last; i++) {
        const auto& game = library.games[size_t(games[size_t(i)])];
        const Box box {area.x, area.y + float(i) * high - grid.scroll.now, wide, high - 4};
        const bool focus = active && i == grid.focus;
        if (focus) canvas.fill(box, look.base, ROUND);
        const float middle = box.y + box.h / 2;
        float x = box.x + ROW_EDGE;
        if (!withArtwork) {
            drawArtwork(game, {box.x + 8, middle - 20, 40, 40}, 40, SMALL_ROUND);
            x = box.x + 62;
        }
        const float most = box.right() - x - 48;
        canvas.text(x, middle - 9, game.title, {.size = 16, .color = focus ? look.onBase : look.text, .bold = true, .most = most});
        canvas.text(x, middle + 11, game.systemName, {.size = 13, .color = focus ? look.onBase : look.muted, .most = most});
        if (game.favorite) drawIcon("star", {box.right() - ROW_EDGE - 20, middle - 10, 20, 20}, STAR);
        hit(box, [this, &grid, i] {
            onTabs = false;
            if (&grid == &foundGrid) onResults = true;
            grid.set(i);
        });
    }
    canvas.unclip();
    drawScrollbar({rows.right() + (GAP - BAR) / 2, area.y, BAR, area.h - 4}, grid.scroll, area.h);
    if (!withArtwork || size_t(grid.focus) >= games.size()) return;
    const auto& game = library.games[size_t(games[size_t(grid.focus)])];
    const Box art {area.right() - size, area.y, size, size};
    drawArtwork(game, art, size, ROUND);
    canvas.text(art.x, art.bottom() + 28, game.title, {.size = 20, .color = look.text, .bold = true, .most = size});
    canvas.text(art.x, art.bottom() + 53, game.systemName, {.size = 15, .color = look.muted, .most = size});
    canvas.text(art.x, art.bottom() + 74, game.played, {.size = 15, .color = look.muted, .most = size});
}

// The tabs.

void Ui::drawHome(const Box& area) {
    if (strips.empty()) return drawNoGames(area);
    const bool large = viewOf(Place::Home) == View::Large;
    const float room = area.w - 2 * MARGIN, scale = canvas.scale();
    // The same tiles as in the other tabs, in the same columns.
    const auto [columns, size] = columnsOf(room, large ? LARGE_TILE : SMALL_TILE, scale);
    // Names have a second line if as many rows still fit.
    const auto rowsWith = [&, size = size](float texts) { return std::max(1, int(area.h / (UNDER_TITLE + size + texts))); };
    const int nameLines = rowsWith(TWO_LINES) == rowsWith(TEXTS) ? 2 : 1;
    const float high = size + (nameLines == 2 ? TWO_LINES : TEXTS), pitch = (room - size) / float(std::max(1, columns - 1)), row = UNDER_TITLE + high;
    // Always whole rows from the top, the last ones too. The next one's title shows whole.
    const int fit = std::max(1, int(area.h / row));
    const float section = row + std::clamp((area.h - TITLE - 12) / float(fit) - row, 0.0f, large ? 12.0f : GAP);
    homeScroll.most = float(std::max(0, int(strips.size()) - fit)) * section;
    if (std::exchange(followStrip, false)) homeScroll.to(float(strip - fit + 1) * section);
    glide(homeScroll);
    scrolls(area, homeScroll, false);
    for (int s = 0; s < int(strips.size()); s++) {
        auto& each = strips[size_t(s)];
        auto& grid = each.grid;
        const float y = std::round((area.y + float(s) * section - homeScroll.now) * scale) / scale;
        // The big one takes whole columns.
        const int heroColumns = each.hero ? std::clamp(int(std::lround(((size + TEXTS) * 2.8f + GAP) / pitch)), 1, columns) : 1;
        const auto columnOf = [&](int i) { return i == 0 ? 0 : i + heroColumns - 1; };
        const auto boxOf = [&, size = size](int i) {
            const float x = area.x + MARGIN + std::round((float(columnOf(i)) * pitch - grid.scroll.now) * scale) / scale;
            return i == 0 && each.hero ? Box {x, y + UNDER_TITLE, float(heroColumns - 1) * pitch + size, high} : Box {x, y + UNDER_TITLE, size, size};
        };
        grid.scroll.most = float(columnOf(grid.count - 1) + (grid.count == 1 ? heroColumns - 1 : 0)) * pitch + size - room;
        // With two more after it.
        if (std::exchange(grid.follow, false)) grid.scroll.to(float(columnOf(grid.focus) - std::max(0, columns - 3)) * pitch);
        glide(grid.scroll);
        animate(grid);
        if (y > area.bottom() || y + section < area.y) continue;
        drawTitle(area.x + MARGIN, y + TITLE, each.title, each.detail);
        const Box row {area.x, y + UNDER_TITLE - 6, area.w, high + 12};
        scrolls(row, grid.scroll, true);
        const bool here = s == strip && !onTabs;
        const auto draw = [&](int i) {
            const auto box = boxOf(i);
            if (box.x > area.right() || box.right() < area.x) return;
            const bool focus = here && i == grid.focus;
            const auto& game = library.games[size_t(each.games[size_t(i)])];
            const float zoom = focus ? grid.zoom : i == grid.last && s == strip ? grid.lastZoom : 0;
            if (i == 0 && each.hero) drawHero(game, box, zoom, focus);
            else drawTile(game, box, zoom, focus, nameLines);
            hit({box.x, box.y, box.w, high}, [this, s, i] {
                onTabs = false;
                strip = s;
                strips[size_t(s)].grid.set(i);
            });
        };
        for (int i = 0; i < grid.count; i++) if (!here || i != grid.focus) draw(i);
        if (here) draw(grid.focus);
    }
}

void Ui::drawGames(const Box& area, Grid& grid, const std::vector<int>& games, Place place, const std::string& title, const std::string& detail) {
    const auto view = viewOf(place);
    const bool active = !onTabs;
    if (view == View::List) {
        drawTitle(area.x + MARGIN, area.y + TITLE, title, detail);
        return drawList({area.x + MARGIN, area.y + UNDER_TITLE, area.w - 2 * MARGIN, area.h - UNDER_TITLE - 8}, grid, games, true, active);
    }
    drawTitle(area.x + MARGIN, area.y + TITLE - grid.scroll.now, title, detail);
    drawTiles(area, grid, games, view == View::Large ? LARGE_TILE : SMALL_TILE, UNDER_TITLE, active);
}

void Ui::drawSystems(const Box& area) {
    const bool large = viewOf(Place::Systems) == View::Large;
    auto& grid = systemsGrid;
    const float room = area.w - 2 * MARGIN, high = large ? 134 : 112, cell = high + GAP, scale = canvas.scale();
    const auto [columns, wide] = columnsOf(room, large ? 215 : 150, scale);
    grid.columns = columns;
    const int rows = (grid.count + columns - 1) / columns;
    grid.scroll.most = mostScroll(rows, UNDER_TITLE, cell, area.h);
    if (std::exchange(grid.follow, false)) grid.scroll.to(scrollTo(grid.focus / columns, UNDER_TITLE, cell, area.h));
    glide(grid.scroll);
    animate(grid);
    scrolls(area, grid.scroll, false);
    drawTitle(area.x + MARGIN, area.y + TITLE - grid.scroll.now, tls("Systems"), "");
    const auto draw = [&, columns = columns, wide = wide](int i) {
        const auto& each = library.systems[size_t(i)];
        const Box box {area.x + MARGIN + columnAt(i % columns, columns, wide, room, scale),
                       std::round((area.y + UNDER_TITLE + float(i / columns) * cell - grid.scroll.now) * scale) / scale, wide, high};
        if (box.y > area.bottom() || box.bottom() < area.y) return;
        const bool focus = !onTabs && i == grid.focus;
        const float zoom = eased(focus ? grid.zoom : i == grid.last ? grid.lastZoom : 0);
        const auto big = box.grown(high * 0.03f * zoom);
        canvas.fill(big, soft(0.055f + 0.045f * zoom), ROUND);
        const float picture = large ? 64 : 48;
        const float x = box.x + wide / 2;
        drawPicture("system:" + each.id, {x - picture, box.y + (large ? 14 : 12), picture * 2, picture});
        canvas.text(x, box.bottom() - 40, each.name, {.size = large ? 15.0f : 13.0f, .color = look.text, .bold = true, .side = Side::Center, .most = wide - 16});
        canvas.text(x, box.bottom() - 20, countOf(size_t(each.games)), {.size = large ? 13.0f : 12.0f, .color = look.muted, .side = Side::Center});
        if (focus) outline(big, ROUND, zoom);
        hit(box, [this, i] {
            onTabs = false;
            systemsGrid.set(i);
        });
    };
    for (int i = 0; i < grid.count; i++) if (i != grid.focus) draw(i);
    if (grid.count > 0) draw(grid.focus);
    else drawNoGames(area);
}

void Ui::drawTyped(const Box& box, const Keyboard& keyboard, const std::string& hint, bool withIcon, bool active) {
    canvas.fill(box, look.dark ? 0x4d000000 : 0x14000000, ROUND);
    float x = box.x + 16;
    if (withIcon) {
        drawIcon("search", {x, box.y + 14, 24, 24}, look.text);
        x += 36;
    }
    const float middle = box.y + box.h / 2;
    if (keyboard.typed.empty()) canvas.text(x, middle, hint, {.size = 19, .color = look.muted, .most = box.right() - x - 16});
    // Its end, where the user is.
    std::string_view text = keyboard.typed;
    // More never fits, and measuring a long code takes long.
    constexpr size_t MOST = 400;
    if (text.size() > MOST) text.remove_prefix(text.size() - MOST);
    while (!text.empty() && (text.front() & 0xc0) == 0x80) text.remove_prefix(1);
    const float room = box.right() - x - 20;
    while (!text.empty() && canvas.widthOf(text, 19, true) > room) {
        text.remove_prefix(1);
        while (!text.empty() && (text.front() & 0xc0) == 0x80) text.remove_prefix(1);
    }
    const float wide = canvas.text(x, middle, text, {.size = 19, .color = look.text, .bold = true});
    if (active) canvas.fill({x + wide + (text.empty() ? -6.0f : 2.0f), middle - 12, 2, 24}, look.accent);
}

void Ui::drawKeyboard(const Box& box, Keyboard& keyboard, bool active, bool search) {
    constexpr float SPACE = 7, HIGH = 44;
    const float key = (box.w - 9 * SPACE) / 10;
    const auto& rows = keysOf(keyboard, search);
    for (int r = 0; r < int(rows.size()); r++) {
        const auto& row = rows[size_t(r)];
        for (int i = 0; i < int(row.size()); i++) {
            const auto& each = row[size_t(i)];
            const float wide = float(each.columns) * (key + SPACE) - SPACE, left = float(each.first) * (key + SPACE);
            const Box place {canvas.isMirrored() ? box.right() - left - wide : box.x + left, box.y + float(r) * (HIGH + SPACE), wide, HIGH};
            const bool focus = active && r == keyboard.row && keyboard.column >= each.first && keyboard.column < each.first + each.columns;
            const bool on = (each.does == Key::Does::Shift && keyboard.shift) || (each.does == Key::Does::Symbols && keyboard.symbols);
            canvas.fill(place, focus ? look.base : soft(on ? 0.22f : 0.08f), SMALL_ROUND);
            const auto text = each.does == Key::Does::Write && search && each.text[0] >= 'a' && each.text[0] <= 'z' ? std::string(1, char(each.text[0] - 32)) : each.text;
            canvas.text(place.x + place.w / 2, place.y + HIGH / 2, text, {.size = 16, .color = focus ? look.onBase : look.text, .bold = true, .side = Side::Center});
            hit(place.grown(SPACE / 2), [this, &keyboard, search, r, column = each.first] {
                onTabs = false;
                if (search) onResults = false;
                keyboard.row = r;
                keyboard.column = column;
            });
        }
    }
}

void Ui::drawSearch(const Box& area) {
    if (library.games.empty()) return drawNoGames(area);
    const float x = area.x + MARGIN, y = area.y + TOP, wide = 470;
    drawTyped({x, y, wide, 52}, searchKeys, tls("Search your games"), true, writing() == &searchKeys);
    drawKeyboard({x, y + 66, wide, 0}, searchKeys, !onResults && !onTabs, true);
    const float left = x + wide + 2 * GAP;
    const Box results {left, area.y, area.right() - MARGIN - left, area.h};
    if (found.empty()) return drawNothing(results, tls("No games with that name"));
    const bool active = onResults && !onTabs;
    const auto view = viewOf(Place::Search);
    if (view == View::List) return drawList({results.x, results.y + TOP, results.w, results.h - TOP - 8}, foundGrid, found, false, active);
    // The margins are the grid's own.
    drawTiles({results.x - MARGIN, results.y, results.w + 2 * MARGIN, results.h}, foundGrid, found, view == View::Large ? LARGE_TILE : SMALL_TILE, TOP, active);
}

void Ui::drawSettings(const Box& area) {
    constexpr float SIDE = 250, ROW = 48;
    const float x = area.x + MARGIN;
    for (int i = 0; i < int(categories.size()); i++) {
        const auto& each = categories[size_t(i)];
        const Box box {x, area.y + TOP + float(i) * (ROW + 2), SIDE, ROW};
        const bool here = i == category, focus = here && !onPage && !onTabs;
        if (here) canvas.fill(box, focus ? look.base : soft(0.08f), ROUND);
        const auto color = focus ? look.onBase : look.text;
        drawIcon(each.icon, {box.x + 16, box.y + (ROW - 24) / 2, 24, 24}, color);
        canvas.text(box.x + 54, box.y + ROW / 2, each.text, {.size = 16, .color = color, .bold = true, .most = SIDE - 64});
        hit(box, nullptr, [this, i] {
            onTabs = onPage = false;
            host.openCategory(category = i);
        });
    }
    if (settings.depth == 0) return;
    const float left = x + SIDE + 24;
    const Box panel {left, area.y + TOP, area.right() - MARGIN - left, area.h - 2 * TOP};
    canvas.fill(panel, look.dark ? soft(0.063f) : WHITE, BIG_ROUND);
    Box inside {panel.x + 10, panel.y + 10, panel.w - 20, panel.h - 20};
    const auto first = hits.size();
    entering(settings.entrance, [&] {
        if (settings.page.about) return drawAbout(panel, settings, onPage && !onTabs);
        if (settings.depth > 1) {
            const float wide = canvas.text(inside.x + 18, inside.y + 18, settings.page.title, {.size = 19, .color = look.text, .bold = true, .most = inside.w * 0.6f});
            canvas.text(inside.x + 32 + wide, inside.y + 19, settings.page.subtitle, {.size = 14, .color = look.muted, .most = inside.w - wide - 60});
            inside = {inside.x, inside.y + 44, inside.w, inside.h - 44};
        }
        drawPage(inside, settings, onPage && !onTabs);
    });
    for (auto i = first; i < hits.size(); i++) {
        hits[i].focus = [this, was = std::move(hits[i].focus)] {
            onPage = true;
            onTabs = false;
            was();
        };
    }
}

void Ui::drawAbout(const Box& panel, PageView& view, bool active) {
    constexpr float EDGE = 28, BETWEEN = 14, HIGH = 50, SMALL = 12.5f, NAME = 42, LINE = 17, BESIDE = 44, PARAGRAPH = 14, MOST_ICON = 300;
    const auto& page = view.page;
    drawPicture(look.dark ? "about:window-dark" : "about:window-light", panel, WHITE, BIG_ROUND);

    // From the bottom up: what's after the buttons, and these.
    const float inside = panel.w - 2 * EDGE, buttons = float(std::ranges::count_if(page.rows, &Row::canFocus)), each = (inside - BETWEEN * (buttons - 1)) / buttons;
    float low = panel.bottom() - 18;
    for (auto row = page.rows.rbegin(); row != page.rows.rend() && !row->canFocus(); ++row) {
        low -= canvas.heightOf(row->text, inside, SMALL);
        canvas.paragraph(panel.x + EDGE, low, inside, row->text, SMALL, look.muted, false, true);
    }
    low -= 14 + HIGH;

    // The texts beside the picture, all of it in the middle of the room that's left.
    struct Part { std::string_view text; float size, space; bool strong, bold; };
    std::vector<Part> parts {{page.title, NAME, 4, true, true}, {page.subtitle, LINE, PARAGRAPH, false, false}};
    view.places.clear();
    for (int i = 0; i < int(page.rows.size()); i++) {
        const auto& row = page.rows[size_t(i)];
        if (!row.canFocus()) {
            if (parts.size() - 2 == size_t(i)) parts.push_back({row.text, LINE, PARAGRAPH, row.strong, false});
            view.places.push_back({0, 0, 0, 0});
            continue;
        }
        const float before = float(std::ranges::count_if(view.places, [](const Box& place) { return place.w > 0; }));
        view.places.push_back({panel.x + EDGE + before * (each + BETWEEN), low, each, HIGH});
        drawButton(view.places.back(), row, active && i == view.focus);
        hit(view.places.back(), [&view, i] { view.focus = i; });
    }
    const float room = low - panel.y, icon = std::min({MOST_ICON, room - 2 * EDGE, inside * 0.4f}), most = inside - icon - BESIDE;
    float wide = 0, high = -PARAGRAPH;
    for (const auto& part : parts) {
        for (size_t at = 0; at <= part.text.size();) {
            const auto end = std::min(part.text.find('\n', at), part.text.size());
            wide = std::max(wide, canvas.widthOf(part.text.substr(at, end - at), part.size, part.bold));
            at = end + 1;
        }
    }
    wide = std::min(wide + 2, most);
    for (const auto& part : parts) high += canvas.heightOf(part.text, wide, part.size, part.bold) + part.space;
    const float x = panel.x + (panel.w - icon - BESIDE - wide) / 2;
    drawPicture(page.picture, {x, panel.y + (room - icon) / 2, icon, icon});
    float y = panel.y + (room - high) / 2;
    for (const auto& part : parts) y += canvas.paragraph(x + icon + BESIDE, y, wide, part.text, part.size, part.strong ? look.text : look.muted, part.bold) + part.space;
}

// Pages.

float Ui::layOut(PageView& view, float wide) {
    constexpr float LEAST_COLUMN = 440, LEAST_CARD = 180;
    const auto& rows = view.page.rows;
    view.places.clear();
    view.groups.clear();
    if (view.page.cards) {
        const auto [columns, each] = columnsOf(wide, LEAST_CARD, canvas.scale());
        const float high = (each - 16) * 0.75f + 66;
        for (int i = 0; i < int(rows.size()); i++) view.places.push_back({columnAt(i % columns, columns, each, wide, canvas.scale()), float(i / columns) * (high + GAP), each, high});
        return view.places.empty() ? 0 : view.places.back().bottom();
    }
    const float grow = view.grow;
    const auto highOf = [this, grow](const Row& row, float wide) {
        const float size = 15 * grow;
        return row.danger ? canvas.heightOf(row.text, wide - 2 * WARNING_EDGE - WARNING_ICON, size) + 22 : canvas.heightOf(row.text, wide - 36, size) + 16;
    };
    if (view.page.dialog) {
        constexpr float EDGE = 18, BETWEEN = 10, HIGH = 44;
        const float most = wide - 2 * EDGE, between = 14;
        const auto wideOf = [this](const Row& row) { return canvas.widthOf(row.text, 16, true) + 44 + (row.icon.empty() ? 0 : BUTTON_ICON_SPACE); };
        float top = 0, each = 110, buttons = 0;
        for (const auto& row : rows) if (row.canFocus()) buttons++, each = std::max(each, wideOf(row));
        const float room = most - BETWEEN * (buttons - 1);
        const bool aside = each * buttons <= room;
        float x = wide - EDGE - (each + BETWEEN) * buttons + BETWEEN;
        for (const auto& row : rows) {
            if (!row.canFocus()) {
                // A text has the edge in it already (see drawRow), a warning's box hasn't.
                const float edge = row.danger ? EDGE : 0;
                view.places.push_back({edge, top, wide - 2 * edge, highOf(row, wide - 2 * edge)});
                top = view.places.back().bottom() + between;
            } else if (aside) {
                view.places.push_back({x, top, each, HIGH});
                x = view.places.back().right() + BETWEEN;
            } else {
                view.places.push_back({EDGE, top, most, HIGH});
                top += HIGH + BETWEEN;
            }
        }
        return view.places.empty() ? 0 : view.places.back().bottom() + 6;
    }
    const bool two = wide >= 2 * LEAST_COLUMN + GAP && std::ranges::any_of(rows, &Row::second);
    const float each = two ? (wide - GAP) / 2 : wide, edge = view.grouped ? GROUP_EDGE : 0, inside = each - 2 * edge;
    std::array<float, 2> tops {};
    // Where the card of each column starts, while there's one.
    std::array<std::optional<float>, 2> starts;
    const auto endGroup = [&](size_t column) {
        if (!starts[column]) return;
        const float bottom = tops[column] - 2 + edge;
        view.groups.push_back({float(column) * (each + GAP), *starts[column], each, bottom - *starts[column]});
        tops[column] = bottom + GROUP_GAP;
        starts[column].reset();
    };
    bool second = !rows.empty() && rows.front().second;
    for (const auto& row : rows) {
        const size_t column = two && row.second ? 1 : 0;
        if (row.kind == Row::Kind::Heading && row.text.empty()) {
            // Only a new card, or a line.
            const float high = view.grouped ? 0 : LINE_ROOM;
            endGroup(column);
            view.places.push_back({float(column) * (each + GAP), tops[column], each, high});
            tops[column] += high;
            continue;
        }
        if (row.kind == Row::Kind::Heading || std::exchange(second, row.second) != row.second) endGroup(column);
        if (view.grouped && row.kind != Row::Kind::Heading && !starts[column]) {
            starts[column] = tops[column];
            tops[column] += edge;
        }
        const float high = row.kind == Row::Kind::Heading ? 38 * grow : row.kind == Row::Kind::Note ? highOf(row, inside) + (row.danger ? 8 : 0) :
                           row.detail.empty() ? view.rowHigh : 42 * grow + canvas.heightOf(row.detail, inside * 0.68f, 13 * grow);
        // A warning is a box: it doesn't touch the row before it.
        if (row.danger && row.kind == Row::Kind::Note && tops[column] > 0) tops[column] += 6;
        view.places.push_back({float(column) * (each + GAP) + edge, tops[column], inside, high});
        tops[column] += high + 2;
    }
    if (view.grouped) {
        endGroup(0);
        endGroup(1);
        return std::max({0.0f, tops[0] - GROUP_GAP, tops[1] - GROUP_GAP});
    }
    // Nothing comes after the last one.
    return std::max({0.0f, tops[0] - 2, tops[1] - 2});
}

/** Lit from inside: the picture's own shades still show. */
static void light(Canvas& canvas, const Box& place, float size, const std::vector<Point>& shape, Color color) {
    for (const float width : {30.0f, 20.0f, 11.0f}) canvas.line(place, size, shape, faded(color, 0.18f), width, true);
    canvas.shape(place, size, shape, faded(color, 0.84f));
}

Box Ui::drawGamepad(const Box& area, PageView& view) {
    constexpr float SPACE = 24, LEAST_ROWS = 400, NUMBERS = 56;
    const auto& shown = *view.page.gamepad;
    const auto& shapes = *shown.shapes;
    const float ratio = shapes.body.h / shapes.body.w;
    // Next to the rows, or over them where there's no room.
    const bool aside = area.w >= LEAST_ROWS * 1.8f;
    const float wide = aside ? std::min(area.w - LEAST_ROWS - SPACE, area.w * 0.5f) : std::min(area.w, area.h * 0.4f / ratio);
    const float high = wide * ratio, size = wide / shapes.body.w;
    const Box body {aside ? area.right() - wide : area.x + (area.w - wide) / 2, area.y + (aside ? std::max(0.0f, (area.h - high - NUMBERS) / 2) : 0), wide, high};
    // Of a box in the picture. It's never mirrored.
    const auto placed = [&](const Box& box) {
        const float x = box.x * size, w = box.w * size;
        return Box {canvas.isMirrored() ? body.right() - x - w : body.x + x, body.y + box.y * size, w, box.h * size};
    };
    const auto around = [](Point middle, float radius) { return Box {middle.x - radius, middle.y - radius, radius * 2, radius * 2}; };
    const float bright = shown.connected ? 1 : 0.45f;
    drawPicture("gamepad:body", body, faded(WHITE, bright));

    // Where the buttons of the row are; not in the test, which is for the real ones.
    const auto* row = view.row();
    const auto isOf = [&](int code) { return !testing && row != nullptr && std::ranges::find(row->codes, code) != row->codes.end(); };
    const auto mark = [&](const std::vector<Point>& shape) { canvas.line(body, size, shape, look.accent, 9, true); };
    for (const auto& [button, shape] : shapes.buttons) {
        if (gamepad.down(button)) light(canvas, body, size, shape, look.base);
        if (isOf(button)) mark(shape);
    }
    for (const int side : {0, 1}) {
        const int trigger = side == 0 ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
        const auto& shape = shapes.triggers[size_t(side)];
        // Filled from below, as far as it's pressed.
        if (const float pressed = gamepad.axes[size_t(trigger)]; pressed > 0.01f) {
            const auto [top, bottom] = std::ranges::minmax(shape, {}, &Point::y);
            const float start = pressed > 0.98f ? top.y - 20 : bottom.y - (bottom.y - top.y) * pressed;
            canvas.clip(placed({0, start, shapes.body.w, bottom.y + 20 - start}));
            light(canvas, body, size, shape, look.base);
            canvas.unclip();
        }
        if (isOf(app::axisCode(trigger, true))) mark(shape);

        const int x = side == 0 ? SDL_GAMEPAD_AXIS_LEFTX : SDL_GAMEPAD_AXIS_RIGHTX, y = side == 0 ? SDL_GAMEPAD_AXIS_LEFTY : SDL_GAMEPAD_AXIS_RIGHTY;
        const auto middle = shapes.sticks[size_t(side)];
        const auto moved = [&](float right, float down) { return Point {middle.x + right * shapes.stickMoves, middle.y + down * shapes.stickMoves}; };
        const auto circle = [&](Point at) {
            auto points = shapes.stick;
            for (auto& point : points) point = {point.x + at.x, point.y + at.y};
            return points;
        };
        const auto now = moved(gamepad.axes[size_t(x)], gamepad.axes[size_t(y)]);
        const bool pressed = gamepad.down(side == 0 ? SDL_GAMEPAD_BUTTON_LEFT_STICK : SDL_GAMEPAD_BUTTON_RIGHT_STICK);
        if (pressed) light(canvas, body, size, circle(now), look.base);
        drawPicture("gamepad:stick", placed(around(now, shapes.stickSize)), faded(WHITE, bright));
        if (pressed) canvas.shape(body, size, circle(now), faded(look.base, 0.6f));
        if (isOf(side == 0 ? SDL_GAMEPAD_BUTTON_LEFT_STICK : SDL_GAMEPAD_BUTTON_RIGHT_STICK)) mark(circle(now));
        for (const bool more : {false, true}) {
            if (isOf(app::axisCode(x, more))) mark(circle(moved(more ? 1 : -1, 0)));
            if (isOf(app::axisCode(y, more))) mark(circle(moved(0, more ? 1 : -1)));
        }
    }
    for (size_t i = 0; i < shapes.face.size(); i++) {
        const auto& label = shown.labels[i];
        const auto color = gamepad.down(int(i)) ? look.onBase : faded(solid(0xe4e6ea), bright);
        const auto middle = shapes.face[i];
        if (label.line.empty()) {
            const auto place = placed(around(middle, 50));
            canvas.text(place.x + place.w / 2, place.y + place.h / 2, label.text,
                        {.size = shapes.faceSize * size * (label.text.size() > 1 ? 0.8f : 1.15f), .color = color, .bold = true, .side = Side::Center});
            continue;
        }
        for (const auto* line : {&label.line, &label.other}) {
            if (line->empty()) continue;
            auto points = *line;
            for (auto& point : points) point = {point.x + middle.x, point.y + middle.y};
            canvas.line(body, size, points, color, shapes.faceSize * 0.15f, label.closed);
        }
    }

    const float below = body.bottom() + 16;
    if (!shown.connected) {
        canvas.text(body.x + wide / 2, below, tls("Connect a gamepad to try it here"), {.size = 15, .color = look.text, .side = Side::Center, .most = wide});
    } else {
        // A worn stick doesn't come back to the middle.
        const auto percent = [&](int axis) { return std::to_string(std::lround(gamepad.axes[size_t(axis)] * 100)) + '%'; };
        const auto numbers = [&](const Box& place, Side side, const char* name, int trigger, int x, int y) {
            // On the picture's own side.
            const bool right = (side == Side::Right) != canvas.isMirrored();
            const Canvas::Text how {.size = 14, .color = look.muted, .side = right ? Side::Right : Side::Left, .most = place.w};
            canvas.text(right ? place.right() : place.x, below, std::string(name) + "  " + percent(trigger), how);
            canvas.text(right ? place.right() : place.x, below + 20, "Stick  " + percent(x) + ", " + percent(y), how);
        };
        const float half = shapes.body.w / 2;
        numbers(placed({0, 0, half, 1}), Side::Left, "L2", SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY);
        numbers(placed({half, 0, half, 1}), Side::Right, "R2", SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY);
    }
    if (aside) return {area.x, area.y, area.w - wide - SPACE, area.h};
    const float used = high + NUMBERS;
    return {area.x, area.y + used, area.w, area.h - used};
}

void Ui::drawPage(const Box& whole, PageView& view, bool active) {
    const auto area = view.page.gamepad ? drawGamepad(whole, view) : whole;
    const float all = layOut(view, area.w);
    const auto& rows = view.page.rows;
    view.scroll.most = all - area.h;
    if (std::exchange(view.follow, false) && size_t(view.focus) < rows.size()) {
        const float top = view.places[size_t(view.focus)].y, bottom = view.places[size_t(view.focus)].bottom();
        const auto noneBefore = std::none_of(rows.begin(), rows.begin() + view.focus, [](const Row& row) { return row.canFocus(); });
        if (noneBefore) view.scroll.to(0);
        else if (top < view.scroll.target + 30 || bottom > view.scroll.target + area.h - 30) view.scroll.to((top + bottom) / 2 - area.h / 2);
        // A page just opened starts there.
        if (view.scroll.now == 0) view.scroll.now = std::clamp(view.scroll.target, 0.0f, std::max(0.0f, view.scroll.most));
    }
    glide(view.scroll);
    scrolls(area, view.scroll, false);
    canvas.clip(area);
    for (const auto& group : view.groups) canvas.fill({area.x + group.x, area.y + group.y - view.scroll.now, group.w, group.h}, look.dark ? faded(panelColor(), 0.65f) : faded(WHITE, 0.8f), BIG_ROUND);
    for (int i = 0; i < int(rows.size()); i++) {
        const auto& place = view.places[size_t(i)];
        const Box box {area.x + place.x, area.y + place.y - view.scroll.now, place.w, place.h};
        if (box.y > area.bottom() || box.bottom() < area.y) continue;
        if (view.page.cards) drawCard(box, rows[size_t(i)], active && i == view.focus);
        else if (view.page.dialog && rows[size_t(i)].canFocus()) drawButton(box, rows[size_t(i)], active && i == view.focus);
        else drawRow(box, rows[size_t(i)], active && i == view.focus, view.grow);
        if (!rows[size_t(i)].canFocus()) continue;
        const float top = std::max(box.y, area.y);
        hit({box.x, top, box.w, std::min(box.bottom(), area.bottom()) - top}, [&view, i] { view.focus = i; });
        if (rows[size_t(i)].kind != Row::Kind::Slider || rows[size_t(i)].disabled) continue;
        hits.push_back({{sliderBar.x - 12, top, sliderBar.w + 24, hits.back().box.h}, hits.back().focus, {}, [this, &view, i, bar = sliderBar](float x) {
            if (size_t(i) >= view.page.rows.size()) return;
            auto& row = view.page.rows[size_t(i)];
            if (row.kind != Row::Kind::Slider) return;
            const float steps = float(row.most - row.least) / float(row.step);
            slideTo(row, row.least + int(std::lround(std::clamp((x - bar.x) / bar.w, 0.0f, 1.0f) * steps)) * row.step);
        }});
    }
    canvas.unclip();
    drawScrollbar({area.right() + (view.grouped ? 8 : 2), area.y, 4, area.h}, view.scroll, area.h);
}

void Ui::drawScrollbar(const Box& place, const Glide& glide, float shown) {
    if (glide.most <= 1) return;
    const float high = std::max(30.0f, place.h * shown / (shown + glide.most));
    canvas.fill({place.x, place.y + (place.h - high) * glide.now / glide.most, place.w, high}, soft(0.3f), place.w / 2);
}

/** [focus]: on the accent's color. */
void Ui::drawSwitch(float right, float middle, bool on, bool focus, float opacity) {
    canvas.fill({right - 44, middle - 12, 44, 24}, faded(on ? (focus ? look.onBase : look.accent) : solid(look.dark ? 0x5a5a5a : 0xa0a0a0), opacity), 12);
    canvas.circle(on ? right - 12 : right - 32, middle, 9, on ? (focus ? look.base : look.dark ? BLACK : WHITE) : WHITE);
}

void Ui::drawRow(const Box& box, const Row& row, bool focus, float grow) {
    float x = box.x + 18;
    if (row.kind == Row::Kind::Heading) {
        if (row.text.empty() && box.h > 0) canvas.fill({x, box.y + box.h / 2, box.w - 36, 1}, soft(0.12f));
        canvas.text(x, box.y + 24 * grow, row.text, {.size = 14 * grow, .color = look.accent, .bold = true, .most = box.w - 36});
        return;
    }
    if (row.kind == Row::Kind::Note) {
        if (row.danger) return drawWarning(box, row, 15 * grow);
        if (row.busy) {
            const float middle = box.y + box.h / 2;
            drawLoadingBar({x, middle - BAR_HIGH / 2, BAR_WIDE, BAR_HIGH});
            x += BAR_WIDE + 16;
            canvas.text(x, middle, row.text, {.size = 15 * grow, .color = look.muted, .most = box.right() - x - 18});
            return;
        }
        canvas.paragraph(x, box.y + 6, box.w - 36, row.text, 15 * grow, row.strong ? look.text : look.muted);
        return;
    }
    if (focus) canvas.fill(box, look.base, ROUND);
    const float nameSize = 16 * grow, valueSize = 15 * grow, detailSize = 13 * grow, iconSize = std::round(24 * grow);
    const float shown = row.disabled ? 0.45f : 1;
    const auto text = faded(focus ? look.onBase : row.danger && row.longest.empty() ? red() : look.text, shown), quiet = faded(focus ? look.onBase : look.muted, shown);
    const float middle = box.y + box.h / 2;
    if (!row.icon.empty()) {
        drawIcon(row.icon, {x, middle - iconSize / 2, iconSize, iconSize}, row.icon == "star" ? faded(STAR, shown) : text);
        x += iconSize + 14;
    }

    if (row.check) {
        const Box place {x, middle - 11, 22, 22};
        const auto color = faded(focus ? look.onBase : look.accent, shown);
        if (row.chosen != 0) {
            canvas.fill(place, color, 5);
            drawIcon("check-light", {x + 2, middle - 9, 18, 18}, focus ? look.base : look.dark ? BLACK : WHITE);
        } else canvas.outline(place, focus ? color : quiet, 5, 2);
        x += 36;
    }

    // From the right.
    float right = box.right() - 18;
    if (row.kind == Row::Kind::Switch && !row.check) {
        const bool on = row.chosen != 0;
        drawSwitch(right, middle, on, focus, shown);
        right -= 58;
    } else if (row.kind == Row::Kind::Slider) {
        const auto number = row.choices.empty() ? std::to_string(row.chosen) + row.unit : row.choices[size_t(row.chosen)].text;
        float room = 72;
        for (const auto& each : row.choices) room = std::max(room, canvas.measure(each.text, valueSize, false) + 20);
        canvas.text(right, middle, number, {.size = valueSize, .color = quiet, .side = Side::Right});
        // Shorter in the menu, for the name to fit.
        const float wide = std::clamp(right - room - 14 - x - canvas.measure(row.text, nameSize, true) - 2, 50.0f, 180.0f);
        const Box bar {right - room - wide, middle - 2.5f, wide, 5};
        sliderBar = bar;
        const float part = row.most > row.least ? float(row.chosen - row.least) / float(row.most - row.least) : 0;
        canvas.fill(bar, focus ? 0x50ffffff : solid(look.dark ? 0x555555 : 0xc0c0c0), 2.5f);
        const auto filled = faded(focus ? look.onBase : look.accent, shown);
        canvas.fill({bar.x, bar.y, bar.w * part, bar.h}, filled, 2.5f);
        canvas.circle(bar.x + bar.w * part, middle, 8, filled);
        right = bar.x - 14;
    } else {
        const auto* choice = row.kind == Row::Kind::Choice && size_t(row.chosen) < row.choices.size() ? &row.choices[size_t(row.chosen)]
                             : row.kind == Row::Kind::Action && !row.choices.empty() ? row.choices.data() : nullptr;
        if (row.marked || (!row.device.empty() && row.device == lastDevice)) {
            canvas.circle(right - 8, middle, 5, focus ? look.onBase : look.accent);
            right -= 28;
        }
        if (!row.longest.empty()) {
            const float wide = canvas.measure(row.longest, valueSize, false);
            if (row.found) drawPicture(look.dark ? "icon:found-dark" : "icon:found-light", {right - wide / 2 - 11, middle - 11, 22, 22});
            else canvas.text(right - wide, middle, row.value, {.size = valueSize, .color = row.danger && !focus ? faded(red(), shown) : quiet});
            right -= wide + 14;
        }
        if (row.more) {
            canvas.text(right, middle - 1, canvas.isMirrored() ? "‹" : "›", {.size = 20, .color = quiet, .side = Side::Right});
            right -= 18;
        }
        if (choice != nullptr && choice->color != 0) {
            canvas.circle(right - 10, middle, 10, choice->color);
            canvas.outline({right - 21, middle - 11, 22, 22}, soft(0.4f), 11, 2);
            right -= 32;
        }
        const auto& value = row.kind == Row::Kind::Choice && choice != nullptr ? choice->text : row.value;
        if (!value.empty() && row.longest.empty()) right -= canvas.text(right, middle, value, {.size = valueSize, .color = quiet, .side = Side::Right, .most = box.w * 0.5f}) + 14;
    }

    const float most = right - x;
    if (row.detail.empty()) {
        canvas.text(x, middle, row.text, {.size = nameSize, .color = text, .bold = true, .most = most});
        return;
    }
    const float wide = std::min(most, box.w * 0.68f), high = canvas.heightOf(row.detail, wide, detailSize);
    canvas.text(x, middle - high / 2 - 2 * grow, row.text, {.size = nameSize, .color = text, .bold = true, .most = most});
    canvas.paragraph(x, middle - high / 2 + 11 * grow, wide, row.detail, detailSize, quiet);
}

/** As in the window's UI and on Android. */
void Ui::drawWarning(const Box& box, const Row& row, float size) {
    const float wide = box.w - 2 * WARNING_EDGE - WARNING_ICON, high = canvas.heightOf(row.text, wide, size);
    canvas.fill({box.x, box.y, box.w, high + 22}, row.caution ? look.cautionLine : look.warningLine, ROUND);
    canvas.fill({box.x + 1, box.y + 1, box.w - 2, high + 20}, row.caution ? look.caution : look.warning, ROUND - 1);
    drawPicture(row.caution ? "icon:caution" : "icon:warning", {box.x + WARNING_EDGE, box.y + 10, 22, 22});
    canvas.paragraph(box.x + WARNING_EDGE + WARNING_ICON, box.y + 11, wide, row.text, size, row.caution ? look.cautionText : look.warningText);
}

/** Of a dialog. */
void Ui::drawButton(const Box& box, const Row& row, bool focus) {
    canvas.fill(box, focus ? look.base : soft(0.09f), ROUND);
    const auto color = focus ? look.onBase : row.danger ? red() : look.text;
    const float space = row.icon.empty() ? 0 : BUTTON_ICON_SPACE, most = box.w - 24 - space, middle = box.y + box.h / 2;
    if (!row.icon.empty()) {
        const float used = space + std::min(most, canvas.widthOf(row.text, 16, true));
        drawIcon(row.icon, {box.x + (box.w - used) / 2, middle - BUTTON_ICON / 2, BUTTON_ICON, BUTTON_ICON}, color);
    }
    canvas.text(box.x + (box.w + space) / 2, middle, row.text, {.size = 16, .color = color, .bold = true, .side = Side::Center, .most = most});
}

void Ui::drawPreview(const Box& box, const Row& row, Color color, float shown) {
    if (row.picture == "none") {
        canvas.outline(box, soft(0.25f), SMALL_ROUND, 2);
        canvas.text(box.x + box.w / 2, box.y + box.h / 2, "+", {.size = 30, .color = color, .side = Side::Center});
        return;
    }
    canvas.fill(box, BLACK, SMALL_ROUND);
    drawPicture(row.picture, box, faded(WHITE, shown), SMALL_ROUND);
}

void Ui::drawCard(const Box& box, const Row& row, bool focus) {
    const float shown = row.disabled ? 0.45f : 1;
    const auto text = faded(focus ? look.onBase : look.text, shown), quiet = faded(focus ? look.onBase : look.muted, shown);
    canvas.fill(box, focus ? look.base : look.dark ? 0x4d000000 : soft(0.06f), ROUND);
    const Box place {box.x + 8, box.y + 8, box.w - 16, (box.w - 16) * 0.75f};
    if (!row.picture.empty()) drawPreview(place, row, quiet, shown);
    else drawIcon(row.icon, {place.x + place.w / 2 - 24, place.y + place.h / 2 - 24, 48, 48}, text);
    float most = place.w - 8;
    if (row.marked) {
        canvas.circle(place.right() - 9, place.bottom() + 20, 5, focus ? look.onBase : look.accent);
        most -= 24;
    }
    canvas.text(place.x + 4, place.bottom() + 20, row.text, {.size = 16, .color = text, .bold = true, .most = most});
    canvas.text(place.x + 4, place.bottom() + 41, row.detail, {.size = 13, .color = quiet, .most = place.w - 8});
}

/** As solid as [first]. */
static Color mixed(Color first, Color second, float part) {
    Color result = first & 0xff000000;
    for (const int shift : {0, 8, 16}) result |= uint32_t(std::lerp(float(first >> shift & 0xff), float(second >> shift & 0xff), part) + 0.5f) << shift;
    return result;
}

void Ui::drawPopup(PageView& view, const std::function<void()>& close) {
    const Box screen {0, 0, canvas.width(), canvas.height()};
    hits.clear();
    areas.clear();
    canvas.fill(screen, !view.page.busy ? SHADE : look.dark ? LAYER : LIGHT_LAYER);
    hit(screen, nullptr, close);
    const bool wide = std::ranges::any_of(view.page.rows, [](const Row& row) { return row.kind != Row::Kind::Action || !row.detail.empty() || !row.value.empty(); });
    const float w = std::min(view.page.dialog ? 540.0f : wide ? 640.0f : 450.0f, canvas.width() - 40);
    constexpr float START = 18;
    const float texts = w - 60;
    float top = START;
    if (!view.page.title.empty()) top += canvas.heightOf(view.page.title, texts, 19, true) + 6;
    if (!view.page.subtitle.empty()) top += canvas.heightOf(view.page.subtitle, texts, 14) + 6;
    constexpr float LOADING = 72, LOADING_AROUND = 16;
    const float loadingTop = top + LOADING_AROUND;
    if (view.page.busy) top += LOADING * lemuroid::loading::HIGH + 2 * LOADING_AROUND;
    top += 6;
    // As much under the rows as beside them: they have some of it in them already.
    const float rows = std::min(layOut(view, w - 24), canvas.height() - 2 * FOOTER - 30 - top), high = top + rows + (view.page.dialog ? 12 : 10);
    const Box box {(canvas.width() - w) / 2, (canvas.height() - high) / 2, w, high};
    const auto raised = panelColor();
    canvas.fill(box, raised, BIG_ROUND);
    // A click on it doesn't close it.
    hit(box, nullptr, [] {});
    float y = box.y + START;
    if (!view.page.title.empty()) y += canvas.paragraph(box.x + 30, y, texts, view.page.title, 19, look.text, true) + 6;
    if (!view.page.subtitle.empty()) canvas.paragraph(box.x + 30, y, texts, view.page.subtitle, 14, look.muted);
    canvas.outline(box, soft(0.1f), BIG_ROUND, 1);
    if (view.page.busy) drawLoading({box.x + (w - LOADING) / 2, box.y + loadingTop, LOADING, LOADING * lemuroid::loading::HIGH}, view.page.counts ? activityDone : -1);
    drawPage({box.x + 12, box.y + top, w - 24, rows}, view, true);
}

void Ui::drawSetup(PageView& view, bool active) {
    hits.clear();
    areas.clear();
    drawBackground(look.window);
    hit({0, 0, canvas.width(), canvas.height()}, nullptr, [] {});
    // The old ones first, the same way.
    constexpr float FAR = 48, SPEED = 9;
    if (view.gone < 1 && view.before) {
        view.gone = std::min(1.0f, view.gone + step * SPEED);
        const int mark = canvas.mark();
        drawSetupStep(*view.before, false);
        canvas.moveSince(mark, -view.entrance.dx * FAR * view.gone, 0, 1 - view.gone);
        moving = true;
        return;
    }
    view.before.reset();
    entering(view.entrance, [&] { drawSetupStep(view, active); });
}

/** Its places are the screen's. */
void Ui::drawSetupStep(PageView& view, bool active) {
    using Part = Row::Part;
    const auto& rows = view.page.rows;
    const float w = canvas.width(), bottom = canvas.height() - FOOTER;
    constexpr float HIGH = 46, EDGE = 26, SWATCH = 40, SWATCHES = 10;
    // The app's.
    drawPicture("app", {MARGIN, 28, 52, 52});
    canvas.text(MARGIN + 66, 54, "NeoBandit", {.size = 22, .color = look.text, .bold = true});

    const auto countOf = [&](Part part) { return float(std::ranges::count(rows, part, &Row::part)); };
    const float cards = countOf(Part::Card), swatches = countOf(Part::Color);
    const bool drawn = std::ranges::any_of(rows, [](const Row& row) { return row.part == Part::Card && row.picture.empty(); });
    const auto found = std::ranges::find(rows, Part::Notice, &Row::part);
    const auto* notice = found == rows.end() ? nullptr : &*found;
    const auto wideOf = [&](const Row& row) { return std::max(120.0f, canvas.widthOf(row.text, 17, true) + 2 * EDGE); };
    constexpr float NOTICE = 680, NOTICE_EDGE = 20;
    const float noticeText = notice != nullptr ? NOTICE - 3 * NOTICE_EDGE - wideOf(*notice) : 0;

    const float texts = std::min(760.0f, w - 2 * MARGIN), titleHigh = canvas.heightOf(view.page.title, texts, 32, true), textHigh = canvas.heightOf(view.page.subtitle, texts, 17);
    const float head = 96, buttons = bottom - 22 - HIGH, room = buttons - 12 - head - titleHigh - 10 - textHigh - 30;
    // Four next to each other, or three over the others.
    const float inRow = cards > 4 ? 3 : std::max(1.0f, cards), cardRows = std::ceil(cards / inRow), under = drawn ? 54 : 78;
    const float pictureHigh = drawn ? 108 : std::min(160.0f, (room - (cardRows - 1) * GAP) / std::max(1.0f, cardRows) - under);
    const float cardWide = drawn ? 214 : pictureHigh * 672 / 432 + 20, cardHigh = pictureHigh + under;
    const float cardsHigh = cardRows * (cardHigh + GAP) - GAP;
    const float lines = std::ceil(std::max(0.0f, swatches - (std::fmod(swatches, SWATCHES) == 1 ? 1 : 0)) / SWATCHES);
    const bool named = swatches > 0 && std::fmod(swatches, SWATCHES) == 1;
    // Under them: the one that has a name, and the switch.
    constexpr float BESIDE = 36, TRACK = 44;
    const auto wideInLine = [&](const Row& row) { return canvas.widthOf(row.text, 16) + (row.part == Part::Switch ? 14 + TRACK + 12 : SWATCH + 12); };
    const bool switches = countOf(Part::Switch) > 0;
    float inLine = -BESIDE;
    for (const auto& each : rows) if (each.part == Part::Switch || (each.part == Part::Color && !each.text.empty())) inLine += wideInLine(each) + BESIDE;
    const float inside = cards > 0 ? cardsHigh + (swatches > 0 ? 28 + (lines + (named || switches ? 1.0f : 0.0f)) * (SWATCH + 10) : 0)
                                   : notice != nullptr ? std::max(HIGH, 26 + canvas.heightOf(notice->detail, noticeText, 15)) + 2 * NOTICE_EDGE
                                   : countOf(Part::Primary) + countOf(Part::Button) > 0 ? HIGH : 0;
    const float all = titleHigh + 10 + textHigh + (inside > 0 ? 30 + inside : 0);
    float y = head + std::max(0.0f, (buttons - 12 - head - all) / 2);
    y += canvas.paragraph((w - texts) / 2, y, texts, view.page.title, 32, look.text, true, true) + 10;
    y += canvas.paragraph((w - texts) / 2, y, texts, view.page.subtitle, 17, look.muted, false, true) + 30;

    float row = 0, middleWide = 0;
    for (const auto& each : rows) if (each.part == Part::Primary || each.part == Part::Button) middleWide += wideOf(each) + 12;
    float x = (w - middleWide + 12) / 2;
    float lineX = (w - inLine) / 2;
    int card = 0;
    view.places.clear();
    for (const auto& each : rows) {
        switch (each.part) {
            case Part::Card:
                view.places.push_back({(w - inRow * (cardWide + GAP) + GAP) / 2 + float(card % int(inRow)) * (cardWide + GAP), y + float(card / int(inRow)) * (cardHigh + GAP), cardWide, cardHigh});
                card++;
                break;
            case Part::Switch:
                view.places.push_back({lineX, y + cardsHigh + 28 + lines * (SWATCH + 10), wideInLine(each), SWATCH});
                break;
            case Part::Color: {
                const float top = y + cardsHigh + 28;
                if (each.text.empty()) view.places.push_back({(w - SWATCHES * (SWATCH + 10) + 10) / 2 + std::fmod(row, SWATCHES) * (SWATCH + 10), top + std::floor(row / SWATCHES) * (SWATCH + 10), SWATCH, SWATCH});
                else {
                    view.places.push_back({lineX, top + lines * (SWATCH + 10), wideInLine(each), SWATCH});
                    lineX = view.places.back().right() + BESIDE;
                }
                row++;
                break;
            }
            case Part::Notice: view.places.push_back({(w + NOTICE) / 2 - NOTICE_EDGE - wideOf(each), y + (inside - HIGH) / 2, wideOf(each), HIGH}); break;
            case Part::Previous: view.places.push_back({MARGIN, buttons, wideOf(each), HIGH}); break;
            case Part::Skip: case Part::Next: view.places.push_back({w - MARGIN - wideOf(each), buttons, wideOf(each), HIGH}); break;
            default:
                view.places.push_back({x, y, wideOf(each), HIGH});
                x = view.places.back().right() + 12;
        }
    }
    if (notice != nullptr) {
        const Box box {(w - NOTICE) / 2, y, NOTICE, inside};
        canvas.fill(box, panelColor(), BIG_ROUND);
        canvas.outline(box, soft(0.12f), BIG_ROUND, 1);
        const float high = 26 + canvas.heightOf(notice->detail, noticeText, 15), top = box.y + (inside - high) / 2;
        canvas.text(box.x + NOTICE_EDGE, top + 10, notice->value, {.size = 17, .color = look.text, .bold = true, .most = noticeText});
        canvas.paragraph(box.x + NOTICE_EDGE, top + 26, noticeText, notice->detail, 15, look.muted);
    }
    for (int i = 0; i < int(rows.size()); i++) {
        const auto& each = rows[size_t(i)];
        const auto& box = view.places[size_t(i)];
        const bool focus = active && i == view.focus;
        if (each.part == Part::Card) drawSetupCard(box, each, focus);
        else if (each.part == Part::Color) {
            const float middle = box.y + SWATCH / 2;
            canvas.circle(box.x + SWATCH / 2, middle, 15, each.colors.front());
            if (each.marked) canvas.outline({box.x + 1, box.y + 1, SWATCH - 2, SWATCH - 2}, look.text, SWATCH / 2 - 1, 2);
            if (!each.text.empty()) canvas.text(box.x + SWATCH + 8, middle, each.text, {.size = 16, .color = look.text});
            if (focus) outline(box, SWATCH / 2, 1);
        } else if (each.part == Part::Switch) {
            canvas.text(box.x + 6, box.y + SWATCH / 2, each.text, {.size = 16, .color = faded(look.text, each.disabled ? 0.45f : 1)});
            drawSwitch(box.right() - 6, box.y + SWATCH / 2, each.marked, false, each.disabled ? 0.45f : 1);
            if (focus) outline(box, ROUND, 1);
        } else {
            const bool primary = each.part == Part::Primary || each.part == Part::Next;
            canvas.fill(box, primary ? look.base : soft(0.09f), ROUND);
            canvas.text(box.x + box.w / 2, box.y + HIGH / 2, each.text, {.size = 17, .color = primary ? look.onBase : look.text, .bold = true, .side = Side::Center});
            if (focus) outline(box, ROUND, 1);
        }
        if (active) hit(box, [&view, i] { view.focus = i; });
    }

    // How far it is.
    constexpr float DOT = 9, BETWEEN = 8, LONG = 28;
    const auto& setup = *view.page.setup;
    float dot = (w - float(setup.steps - 1) * (DOT + BETWEEN) - LONG) / 2;
    for (int i = 0; i < setup.steps; i++) {
        const float wide = i == setup.step ? LONG : DOT;
        canvas.fill({dot, buttons + (HIGH - DOT) / 2, wide, DOT}, i == setup.step ? look.base : soft(0.2f), DOT / 2);
        dot += wide + BETWEEN;
    }
}

/** Marked, it has a line around in the accent's color; the focus is the ring around it. */
void Ui::drawSetupCard(const Box& box, const Row& row, bool focus) {
    canvas.fill(box, panelColor(), BIG_ROUND);
    canvas.outline(box, row.marked ? look.accent : soft(0.12f), BIG_ROUND, row.marked ? 2 : 1);
    const float wide = box.w - 20, high = row.picture.empty() ? 108 : wide * 432 / 672;
    const Box place {box.x + 10, box.y + 10, wide, high};
    if (row.picture.empty()) {
        canvas.fill(place, row.colors[0], SMALL_ROUND);
        canvas.outline(place, soft(0.12f), SMALL_ROUND, 1);
        canvas.fill({place.x + 14, place.y + 16, wide * 0.5f, 11}, row.colors[2], 4);
        const float each = (wide - 28 - 16) / 3;
        for (int i = 0; i < 3; i++) canvas.fill({place.x + 14 + float(i) * (each + 8), place.y + 42, each, 50}, row.colors[1], 4);
    } else drawPicture(row.picture, place, WHITE, SMALL_ROUND);
    const Canvas::Text how {.size = 17, .color = look.text, .bold = true, .side = Side::Center, .most = wide};
    canvas.text(box.x + box.w / 2, place.bottom() + 20, row.text, how);
    if (!row.detail.empty()) canvas.text(box.x + box.w / 2, place.bottom() + 45, row.detail, {.size = 14, .color = look.muted, .side = Side::Center, .most = wide});
    if (focus) outline(box, BIG_ROUND, 1);
}

Color Ui::withTint(Color color) const {
    Color tinted = color & 0xff000000;
    for (const int shift : {0, 8, 16}) {
        const auto part = [shift](Color of) { return int(of >> shift & 0xff); };
        tinted |= uint32_t(std::clamp(part(color) + part(look.tint) - part(look.window), 0, 255)) << shift;
    }
    return tinted;
}

void Ui::drawBackground(Color color) {
    const Box screen {0, 0, canvas.width(), canvas.height()};
    if (look.tint == look.window) return canvas.fill(screen, color);
    // The picture's colors are without bands (see app::tintPicture). Until it's there they are only blended.
    const auto name = "tint:" + std::to_string(color & 0xffffff) + ':' + std::to_string(withTint(color) & 0xffffff);
    if (drawPicture(name, screen, faded(WHITE, float(color >> 24) / 255)) == 0) canvas.background(color, withTint(color), app::tintAt);
}

float Ui::menuWidth() const { return std::min(canvas.width() - 2 * std::min(MARGIN, canvas.width() * 0.025f), menu.page.gamepad ? MENU_GAMEPAD : menu.page.wide || menu.page.cards ? MENU_WIDE : MENU_USUAL); }

float Ui::menuMargin() const { return (canvas.width() - menuWidth()) / 2; }

void Ui::drawMenu() {
    const float w = canvas.width(), h = canvas.height();
    const auto& page = menu.page;
    const bool active = popup.depth == 0 && picker.depth == 0 && !asked;
    menu.grow = h >= MENU_ROOM && w >= MENU_ROOM ? MENU_GROWS : 1;
    menu.grouped = !page.clear;
    if (page.clear) {
        // A column at the side: the rest of the picture shows what it changes.
        const Box panel {0, 0, std::min(MENU_SIDE, w * 0.6f), h};
        hit({0, 0, w, h}, nullptr, [this] { press(Button::Back); });
        canvas.fill(panel, overGame());
        hit(panel, nullptr, [] {});
        float y = 24;
        y += canvas.paragraph(34, y, panel.w - 60, page.title, 22, look.text, true) + 4;
        y += canvas.paragraph(34, y, panel.w - 60, page.subtitle, 14, look.muted) + 12;
        canvas.clip(panel);
        entering(menu.entrance, [&] { drawPage({16, y, panel.w - 32, h - y - 12}, menu, active); });
        return canvas.unclip();
    }
    drawBackground(overGame());
    hit({0, 0, w, h}, nullptr, [] {});
    // Its top bar: the game, or the page, and the time. Lower in a low window.
    const Box bar {0, 0, w, std::min(MENU_BAR, h * 0.14f)};
    canvas.fill(bar, barColor());
    const float middle = bar.h / 2, right = w - menuMargin();
    float x = menuMargin();
    if (!page.picture.empty() || !page.otherPicture.empty()) {
        const float size = bar.h - 20;
        const Box place {x, middle - size / 2, size, size};
        const auto there = pictures.find(page.picture + '@' + std::to_string(std::lround(place.w * canvas.scale())) + 'x' + std::to_string(std::lround(place.h * canvas.scale())));
        if (there == pictures.end() || there->second.opacity < 1) drawPicture(page.otherPicture, place);
        if (!page.picture.empty()) drawPicture(page.picture, place, WHITE, SMALL_ROUND);
        x = place.right() + 18;
    }
    const float most = right - 170 - x;
    canvas.text(x, page.subtitle.empty() ? middle : middle - 13, page.title, {.size = 26, .color = look.text, .bold = true, .most = most});
    canvas.text(x, middle + 16, page.subtitle, {.size = 15, .color = look.muted, .most = most});
    drawStatus(middle, right);

    const float space = std::min(GAP, h * 0.036f);
    const Box area {(w - menuWidth()) / 2, bar.bottom() + space, menuWidth(), h - bar.bottom() - FOOTER - 2 * space};
    entering(menu.entrance, [&] { drawPage(area, menu, active); });
}

void Ui::drawTextPopup() {
    const Box screen {0, 0, canvas.width(), canvas.height()};
    hits.clear();
    areas.clear();
    canvas.fill(screen, SHADE);
    hit(screen, nullptr, [] {});
    const float w = std::min(640.0f, canvas.width() - 40), high = canvas.heightOf(asked->title, w - 48, 19, true), h = 18 + high + 14 + 52 + 14 + 6 * 51 + 18;
    const Box box {(screen.w - w) / 2, (screen.h - h - FOOTER) / 2, w, h};
    canvas.fill(box, panelColor(), BIG_ROUND);
    canvas.outline(box, soft(0.1f), BIG_ROUND, 1);
    canvas.paragraph(box.x + 24, box.y + 18, w - 48, asked->title, 19, look.text, true);
    drawTyped({box.x + 24, box.y + 32 + high, w - 48, 52}, asked->keyboard, "", false, true);
    drawKeyboard({box.x + 24, box.y + 98 + high, w - 48, 0}, asked->keyboard, true, false);
}

// Around it all.

void Ui::drawHeader() {
    static const std::array<std::string, 6> TABS = {tls("Home"), tls("All games"), tls("Favorites"), tls("Systems"), tls("Search"), tls("Settings")};
    // For the clock and the battery, whatever they say: the names don't move with them.
    constexpr float STATUS = 215;
    const float middle = 44;
    float x = MARGIN;
    drawPicture("app", {x, middle - 18, 36, 36});
    x += 54;
    x += drawGlyph(canvas.isMirrored() ? "right_shoulder" : "left_shoulder", x, middle, 28, look.text) + 12;
    // Closer, and then smaller, where a language's names need it: up to the clock, with the other button after them.
    float texts = 0;
    for (const auto& each : TABS) texts += canvas.widthOf(each, 17, true);
    const float count = float(TABS.size()), most = canvas.width() - MARGIN - STATUS - x - 34, edge = std::clamp((most - texts) / count - 6, 20.0f, 36.0f);
    const float size = 17 * std::min(1.0f, (most - (edge + 6) * count) / texts), there = eased(tabEntrance.part);
    // Under all the titles: it passes by some on its way.
    float left = x;
    for (int i = 0; i <= int(tab); i++) {
        const float wide = canvas.widthOf(TABS[size_t(i)], size, true) + edge;
        if (i == int(tab)) tabMark = {left, middle - 20, wide, 40};
        left += wide + 6;
    }
    if (tabEntrance.part < 1) {
        tabMark.x = std::lerp(tabMarkBefore.x, tabMark.x, there);
        tabMark.w = std::lerp(tabMarkBefore.w, tabMark.w, there);
    }
    canvas.fill(tabMark, look.base, 20);
    if (onTabs) outline(tabMark, 20);
    for (int i = 0; i < int(TABS.size()); i++) {
        const float wide = canvas.widthOf(TABS[size_t(i)], size, true) + edge;
        const Box box {x, middle - 20, wide, 40};
        const bool here = int(tab) == i;
        canvas.text(x + wide / 2, middle, TABS[size_t(i)], {.size = size, .color = here ? mixed(look.muted, look.onBase, there) : look.muted, .bold = true, .side = Side::Center});
        hit(box, nullptr, [this, i] {
            onTabs = false;
            openTab(Tab(i));
        });
        x += wide + 6;
    }
    drawGlyph(canvas.isMirrored() ? "left_shoulder" : "right_shoulder", x + 6, middle, 28, look.text);
    drawStatus(middle, canvas.width() - MARGIN);
}

Color Ui::red() const { return look.dark ? RED : DARK_RED; }

Color Ui::overGame() const {
    constexpr float SOLID = 0.9f;
    // Darker than the window: with the picture behind it, it looks like it.
    const auto part = [this](int shift) { return uint32_t(float(look.window >> shift & 0xff) * (look.dark ? 0.76f : 1.0f)) << shift; };
    return faded(solid(part(0) | part(8) | part(16)), SOLID);
}

void Ui::drawStatus(float middle, float right) {
    if (battery >= 0) {
        const Box box {right - 28, middle - 7, 26, 14};
        const auto color = battery <= 15 ? red() : look.muted;
        canvas.outline(box, color, 4, 2);
        canvas.fill({box.x + 3.5f, box.y + 3.5f, (box.w - 7) * float(battery) / 100, box.h - 7}, color, 1);
        canvas.fill({box.right() + 1, middle - 3, 2, 6}, color, 1);
        right -= 44;
        right -= canvas.text(right + 8, middle, std::to_string(battery) + "%", {.size = 15, .color = look.muted, .bold = true, .side = Side::Right}) + 10;
    }
    canvas.text(right, middle, clock, {.size = 17, .color = look.muted, .bold = true, .side = Side::Right});
}

std::vector<std::pair<std::string, std::string>> Ui::hints() const {
    using Hints = std::vector<std::pair<std::string, std::string>>;
    const bool keys = buttons == "keyboard";
    if (testing) return {{"east", keys ? tls("Back") : tls("Back (hold)")}};
    if (asked && keys) return {{"south", tls("Done")}, {"west", tls("Delete")}, {"east", tls("Cancel")}};
    if (asked) return {{"south", tls("Type")}, {"west", tls("Delete")}, {"north", tls("Space")}, {"east", tls("Cancel")}};
    const auto* view = picker.depth > 0 ? &picker : popup.depth > 0 ? &popup : inGame ? &menu : nullptr;
    const auto pageHints = [this](const PageView& view, const std::string& back) {
        auto* row = const_cast<PageView&>(view).row();
        Hints all;
        if (row != nullptr) all.push_back({"south", row->kind == Row::Kind::Switch && !row->check ? tls("Change") : tls("Choose")});
        if (row != nullptr && row->options) all.push_back({"west", view.page.optionsText});
        // Only to wait for a button: any would do.
        if (view.page.setup ? view.page.setup->back : &view != &popup || row != nullptr || buttons == "keyboard") all.push_back({"east", back});
        return all;
    };
    if (view != nullptr) return pageHints(*view, view == &menu && menu.depth == 1 ? tls("Resume") : tls("Back"));
    if (onTabs) return {{"south", tls("Choose")}, {"east", tls("Back")}};
    if (focused() != nullptr) return {{"south", tls("Play")}, {"west", tls("Options")}, {"north", tls("Favorite")}, {"back", tls("View")}, {"east", tab == Tab::Home ? tls("Exit") : tls("Back")}};
    if (tab != Tab::Settings && library.games.empty()) {
        Hints all {{"east", tab == Tab::Home ? tls("Exit") : tls("Back")}};
        if (!library.choose.empty()) all.insert(all.begin(), {"south", tls("Choose")});
        return all;
    }
    if (tab == Tab::Search && keys) return {{"south", tls("Results")}, {"west", tls("Delete")}, {"east", tls("Back")}};
    if (tab == Tab::Search) return {{"south", tls("Type")}, {"west", tls("Delete")}, {"north", tls("Space")}, {"back", tls("View")}, {"east", tls("Back")}};
    if (tab == Tab::Systems) return {{"south", tls("Open")}, {"back", tls("View")}, {"east", tls("Back")}};
    if (tab == Tab::Settings && onPage) return pageHints(settings, tls("Back"));
    if (tab == Tab::Settings) return {{"south", tls("Open")}, {"east", tls("Back")}};
    return {{"east", tab == Tab::Home ? tls("Exit") : tls("Back")}};
}

Color Ui::barColor() const { return look.dark ? 0x48000000 : 0x14000000; }

void Ui::drawFooter() {
    // Next to the column, not over it. Dark over the game's own picture.
    const bool clear = inGame && (menu.depth == 0 || menu.page.clear);
    const float left = clear && menu.depth > 0 ? std::min(MENU_SIDE, canvas.width() * 0.6f) : 0;
    const Box bar {left, canvas.height() - FOOTER, canvas.width() - left, FOOTER};
    canvas.fill(bar, clear ? 0x90000000 : barColor());
    hit(bar, nullptr, [] {});
    const float middle = bar.y + FOOTER / 2;
    const bool shaded = (popup.depth > 0 && !popup.page.busy && !popup.page.setup) || picker.depth > 0 || asked;
    const auto color = look.dark || clear || shaded ? WHITE : look.text;
    float x = bar.right() - (inGame && !clear ? menuMargin() : MARGIN);
    const auto all = hints();
    static const std::map<std::string, Button> DOES = {{"south", Button::Accept}, {"east", Button::Back}, {"west", Button::Options}, {"north", Button::Favorite}, {"back", Button::View}};
    for (auto each = all.rbegin(); each != all.rend(); ++each) {
        const float right = x;
        x -= canvas.text(x, middle, each->second, {.size = 15, .color = color, .side = Side::Right}) + 8;
        const float wide = buttons == "keyboard" ? std::max(26.0f, canvas.widthOf(keyOf(each->first), 13, true) + 14) : 26;
        x -= wide;
        drawGlyph(each->first, x, middle, 26, color);
        hit({x - 8, bar.y, right - x + 16, FOOTER}, nullptr, [this, does = DOES.at(each->first)] { press(does); });
        x -= 26;
    }
    if (inGame || activity.empty()) return;
    // As wide for each of them, over its bar.
    constexpr float SIZE = 14, PERCENT_GAP = 20;
    const float last = PERCENT_GAP + canvas.widthOf("100%", SIZE, true);
    float wide = 0;
    for (const auto& each : activityLongest) wide = std::max(wide, canvas.widthOf(each, SIZE));
    wide = std::min(wide + last, x - MARGIN);
    canvas.text(MARGIN, middle - 7, activity, {.size = SIZE, .color = faded(color, 0.7f), .most = wide - last});
    if (activityDone >= 0) canvas.text(MARGIN + wide, middle - 7, std::to_string(int(activityDone * 100)) + '%', {.size = SIZE, .color = color, .bold = true, .side = Side::Right});
    drawLoadingBar({MARGIN, middle + 9, wide, BAR_HIGH}, activityDone);
}

void Ui::drawToast() {
    const auto left = std::chrono::duration<float>(toastEnd - lastDraw).count();
    if (toastText.empty()) return;
    if (left <= 0) return toastText.clear();
    moving = true;
    const auto since = std::chrono::duration<float>(lastDraw - toastStart).count();
    const float opacity = std::clamp(std::min(since * 10, left * 5), 0.0f, 1.0f), wide = std::min(canvas.width() - 2 * MARGIN - 32, canvas.widthOf(toastText, 16, true));
    const Box box {MARGIN, canvas.height() - FOOTER - 60, wide + 32, 44};
    // As the FPS and a game's messages (overlay.cpp).
    canvas.fill(box, faded(LAYER, opacity), ROUND);
    canvas.outline(box, faded(WHITE, 0.14f * opacity), ROUND, 1);
    canvas.text(box.x + 16, box.y + 22, toastText, {.size = 16, .color = faded(solid(0xf5f5f5), opacity), .bold = true, .most = wide + 1});
}

void Ui::drawTab() {
    const float w = canvas.width(), h = canvas.height();
    drawBackground(look.window);
    const Box area {0, HEADER, w, h - HEADER - FOOTER};
    const std::pair now {tab, system};
    if (const auto last = std::exchange(drawnTab, now); last && *last != now) {
        // From the side where its title is, or a system's games from the right.
        const bool after = last->first != tab ? tab > last->first : !system.empty();
        tabEntrance = {0, after ? 1.0f : -1.0f, 0};
        tabMarkBefore = tabMark;
        // Both at once would be too much.
        settings.entrance = {};
    }
    canvas.clip(area);
    entering(tabEntrance, [&] { drawTabContent(area); });
    canvas.unclip();
    // What's scrolled out of the area can't be clicked.
    hits.push_back({{0, 0, w, HEADER}, nullptr, [] {}});
    drawHeader();
}

void Ui::drawTabContent(const Box& area) {
    switch (tab) {
        case Tab::Home: drawHome(area); break;
        case Tab::Games:
            if (allGames.empty()) drawNoGames(area);
            else drawGames(area, allGrid, allGames, Place::Games, tls("All games"), countOf(allGames.size()));
            break;
        case Tab::Favorites:
            if (allGames.empty()) drawNoGames(area);
            else if (library.favorites.empty()) drawNothing(area, tls("Nothing here yet."));
            else drawGames(area, favoritesGrid, library.favorites, Place::Favorites, tls("Favorites"), countOf(library.favorites.size()));
            break;
        case Tab::Systems:
            if (system.empty()) drawSystems(area);
            else drawGames(area, systemGrid, systemGames, Place::SystemGames, library.games[size_t(systemGames.front())].systemName, countOf(systemGames.size()));
            break;
        case Tab::Search: drawSearch(area); break;
        case Tab::Settings: drawSettings(area); break;
    }
}

void Ui::draw(libretrodroid::Graphics& graphics, unsigned width, unsigned height, float density) {
    const auto now = std::chrono::steady_clock::now();
    // After a rest, a step like the others.
    step = moving ? std::clamp(std::chrono::duration<float>(now - lastDraw).count(), 0.001f, 0.05f) : 1.0f / 60;
    lastDraw = now;
    frame++;
    loadingTime += step;
    moving = changed = false;
    if (std::exchange(windowSize, std::pair(width, height)) != std::pair(width, height)) resizing = frame > 1 ? 0.15f : 0;
    else resizing -= step;
    moving = resizing > 0;

    // A few each time: no frame takes long.
    int left = 8;
    for (auto& [name, shown] : pictures) {
        if (shown.pixels.bytes.empty()) continue;
        if (left-- == 0) {
            moving = true;
            break;
        }
        shown.picture = graphics.createPicture(shown.pixels.width, shown.pixels.height, libretrodroid::PixelFormat::RGBA8, true);
        if (shown.picture) shown.picture->upload(shown.pixels.bytes.data(), size_t(shown.pixels.width) * 4);
        shown.pixels = {};
        shown.used = frame;
    }

    hits.clear();
    areas.clear();
    canvas.begin(width, height, inGame ? density * LEAST_SCALE : 0);
    // The menu's comes with it.
    Entrance footer = menu.opening;
    if (!inGame) drawTab();
    else if (menu.depth > 0) entering(menu.opening, [this] { drawMenu(); });
    // What's asked in it goes over it.
    if (popup.depth > 0 && popup.page.setup) setupBehind = popup;
    else if (popup.depth < 2) setupBehind.reset();
    if (setupBehind && !popup.page.setup) {
        setupBehind->gone = setupBehind->entrance.part = 1;
        drawSetup(*setupBehind, false);
    }
    if (popup.depth > 0 && popup.page.setup) entering(popup.opening, [this] { drawSetup(popup, picker.depth == 0 && !asked); });
    else if (popup.depth > 0) entering(popup.opening, [this] { drawPopup(popup, [this] { host.back(Surface::Popup); }); });
    if (picker.depth > 0) entering(picker.opening, [this] { drawPopup(picker, [this] { picker = {}; }); });
    if (asked) entering(asked->opening, [this] { drawTextPopup(); });
    // With the menu that it's of.
    if (inGame && menu.depth > 0) entering(footer, [this] { drawFooter(); });
    else drawFooter();
    drawToast();
    canvas.end(graphics);
    freePictures();
}

} // namespace bigscreen
