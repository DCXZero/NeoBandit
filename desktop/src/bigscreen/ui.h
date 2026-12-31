// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <array>
#include <chrono>
#include <deque>
#include <optional>
#include <utility>

#include "controls.h"
#include "page.h"

namespace bigscreen {

/** What a gamepad, a keyboard or a remote says, wherever its buttons are. */
enum class Button { Up, Down, Left, Right, Accept, Back, Options, Favorite, PreviousTab, NextTab, PageUp, PageDown, View, Menu };

struct Look {
    Color window = solid(0x171717), raised = solid(0x262626), text = solid(0xe5e5e5), muted = solid(0xa3a3a3);
    /** Behind what's chosen, what's over it, and the lines around the focus. */
    Color base = solid(0x0072e4), onBase = WHITE, accent = solid(0x81b7ff);
    /** The window's color where the background tint is the strongest; the same: none. */
    Color tint = window;
    /** Of a warning's box, and a caution's. */
    Color warning = solid(0x450a0a), warningLine = solid(0x7f1d1d), warningText = solid(0xfecaca);
    Color caution = solid(0x422006), cautionLine = solid(0x713f12), cautionText = solid(0xfef08a);
    bool dark = true;
};

struct Game {
    std::string path, title, system, systemName;
    /** For the big tile: time played and when. */
    std::string played;
    /** What a search looks in, in small letters. */
    std::string search;
    bool favorite = false;
};
struct System {
    std::string id, name;
    int games = 0;
};
struct Library {
    /** In the order they show. */
    std::vector<Game> games;
    std::vector<System> systems;
    /** Of the games, by their place. */
    std::vector<int> recent, favorites, mostPlayed, discover;
    /** What shows when there are no games: a title, or none, and why. */
    std::string emptyTitle, empty;
    /** The button that chooses their folder, or none. */
    std::string choose;
};
struct Category {
    std::string text, icon;
};

enum class View { Large, Small, List };
/** Those that remember their view. */
enum class Place { Home, Games, Systems, SystemGames, Search, Favorites };
constexpr size_t PLACES = 6;
enum class Tab { Home, Games, Favorites, Systems, Search, Settings };
/** The rows of Home. */
enum class Shelf { None, Recent, Favorites, MostPlayed, Discover };
/** What the library shows, to go on from there in the window's UI and back. */
struct Where {
    Tab tab = Tab::Home;
    /** Of Home. */
    Shelf shelf = Shelf::None;
    /** Of Systems: the one whose games show, or empty. */
    std::string system;
    /** The path of the one with the focus, or empty. */
    std::string game;
};

/** The height of a page's row. */
constexpr float ROW = 50;

/** Pages of the app: the settings', the menu's of a running game, and one over anything. */
enum class Surface { Settings, Menu, Popup };

/** What the UI asks the app for. It's called on the UI's thread. */
class Host {
public:
    virtual ~Host() = default;
    virtual void run(std::function<void()> what) = 0;
    /** The page before this one, or none. */
    virtual void back(Surface surface) = 0;
    virtual void openCategory(int category) = 0;
    virtual void play(const std::string& path) = 0;
    /** What can be done with a game. */
    virtual void showOptions(const std::string& path) = 0;
    virtual void changeFavorite(const std::string& path) = 0;
    virtual void setView(Place place, View view) = 0;
    /** The user looks for the folder with the games. */
    virtual void chooseGames() = 0;
    /** Leave the UI, or the app. */
    virtual void showExit() = 0;
    /** The app calls givePicture() with it. */
    virtual void askPicture(const std::string& name, unsigned width, unsigned height) = 0;
};

/**
 * The full-screen UI, for gamepads, remotes, keyboards, mice and fingers. It knows nothing of windows, files or
 * how the app works: it shows what it's given and tells what the user chose. Only for one thread.
 */
class Ui {
public:
    /** [rightToLeft]: what the language is. */
    Ui(Host& host, const Fonts& fonts, bool rightToLeft);

    void setLook(const Look& look);
    void setLibrary(Library library);
    void setCategories(std::vector<Category> categories);
    void setViews(const std::array<View, PLACES>& views);
    /** "xbox", "playstation", "switch", "generic"; or "keyboard". */
    void setButtons(const std::string& style);
    bool hasKeyboard() const { return buttons == "keyboard"; }
    /** It was the last thing used, not a keyboard, a mouse or a finger. */
    bool usesGamepad() const { return !hasKeyboard() && !pointed; }
    /** [battery]: percent; -1: none. */
    void setStatus(const std::string& clock, int battery);
    /** What the app is busy with, below; empty: nothing. [done]: from 0 to 1; less: it isn't known. */
    /** [longest]: that its text and others get: it's as wide for all of them. */
    void setActivity(const std::string& text, float done, std::vector<std::string> longest);
    void addLetters(std::vector<uint8_t> font);

    /** [depth]: how many pages back leads out; 0: the surface goes away. */
    void show(Surface surface, int depth, Page page);
    void openTab(Tab tab);
    void goTo(const Where& place);
    Where where() const;
    void toast(const std::string& text);
    /** A keyboard on the screen. [done] runs on the app's thread, and not if the user goes back. [between]: what lines that are pasted get between them. */
    void askText(const std::string& title, const std::string& text, size_t most, std::function<void(std::string)> done, char between = ' ');
    /** Over a running game, only its menu and pages over it show. */
    void setInGame(bool inGame);
    /** There's something to draw, and to use the buttons for. */
    bool isShown() const;
    /** The game is seen behind it only for its looks: nothing over its picture can be read. */
    bool coversGame() const { return menu.depth > 0 && !menu.page.clear && menu.opening.part >= 1; }

    /** An empty one: there isn't any. */
    void givePicture(const std::string& name, unsigned width, unsigned height, Pixels pixels);
    /** Those there weren't may be there now. */
    void lookForPictures();
    /** Those whose names, with an @ at the end, start like this. */
    void forgetPictures(const std::string& start);

    /** The gamepad that the page shows, if any: its id. */
    std::string gamepadShown() const;
    void setGamepad(const app::Controls::GamepadState& state);
    /** Until back is pressed on a keyboard, or held on the gamepad, its buttons only show in the picture. */
    void testGamepad();
    bool isTesting() const { return testing; }
    /** This gamepad or keyboard was used: the rows about it show it. */
    void deviceUsed(const std::string& device);

    void press(Button button);
    /** A key: what it writes, for where the user can write, or else its button. [held]: it's repeating, and only writes. */
    void key(std::optional<Button> button, const std::string& text, bool erases, bool held);
    /** Where the user is writing, if anywhere: as much of it as fits. */
    void paste(const std::string& text);
    /** In pixels. */
    void hover(float x, float y);
    enum class Pointer { Down, Move, Up, Cancel };
    void pointer(Pointer what, float x, float y);
    void optionsAt(float x, float y);
    /** The finger that is down has been there for a while: the options, as with a right click. */
    void hold();
    /** Of a wheel: lines, up is more. */
    void wheel(float x, float y, float lines);

    /** Something changed since the last draw, or is still moving. */
    bool needsDraw() const { return changed || moving; }
    /** [density]: of the screen. Over a game in a small window, the letters keep a size that can be read. */
    void draw(libretrodroid::Graphics& graphics, unsigned width, unsigned height, float density);
    /** The graphics are about to go. */
    void forgetGraphics();

private:
    struct Glide {
        float now = 0, target = 0, most = 0;
        void to(float where) { target = std::max(0.0f, std::min(where, most)); }
    };
    /** A page that has just come: it fades in while it moves to its place. */
    struct Entrance {
        /** 1: it's there. */
        float part = 1;
        /** Where it comes from: 1 is the right, or below. */
        float dx = 0, dy = 0;
        /** Parts a second. */
        float speed = 5.5f;
    };
    /** Of what comes over the rest: only a fade, in a tenth of a second. */
    static constexpr Entrance OPENING {0, 0, 0, 10};
    /** Things in rows and columns. */
    struct Grid {
        int focus = 0, columns = 1, count = 0;
        /** Of a list: how many rows left and right go. */
        int page = 0;
        Glide scroll;
        /** To the focus, the next time it's drawn. */
        bool follow = false;
        /** The one with the focus gets bigger, the one before smaller. */
        float zoom = 1;
        int last = -1;
        float lastZoom = 0;
        bool move(int dx, int dy);
        void set(int to);
    };
    struct Strip {
        Shelf shelf = Shelf::None;
        std::string title, detail;
        std::vector<int> games;
        /** Its first one is big. */
        bool hero = false;
        Grid grid;
    };
    struct PageView {
        Page page;
        int depth = 0, focus = -1;
        /** Of the pages before. */
        std::vector<int> earlier;
        Glide scroll;
        /** Of the rows, from the page's corner; as they were last drawn. */
        std::vector<Box> places;
        /** Its rows are in cards, one for each heading; and where these are. */
        bool grouped = false;
        std::vector<Box> groups;
        /** Of a row with one line. */
        float rowHigh = ROW;
        /** Its letters and rows are bigger than they usually are. */
        float grow = 1;
        bool follow = false;
        Entrance entrance;
        /** The setup's step before, on its way out: until 1. */
        std::shared_ptr<PageView> before;
        float gone = 1;
        /** Of the whole surface, when there was none. */
        Entrance opening;
        void open(int newDepth, Page newPage);
        bool move(int dy);
        /** To the row at the other end. */
        void wrap(int dy);
        /** To the row beside, if there's one. */
        bool aside(int dx);
        /** The closest row that way, or none: -1. */
        int next(int dy) const;
        Row* row();
    };
    struct Keyboard {
        int row = 1, column = 4;
        bool shift = false, symbols = false;
        std::string typed;
    };
    struct Key {
        std::string text;
        int first, columns;
        enum class Does { Write, Space, Erase, Clear, Shift, Symbols, Cancel, Done } does = Does::Write;
    };
    struct Hit {
        Box box;
        std::function<void()> focus;
        /** Null: the same as Accept. */
        std::function<void()> does;
        /** Of a slider: to there. */
        std::function<void(float x)> slide = {};
    };
    struct ScrollArea {
        Box box;
        Glide* glide;
        bool sideways;
        float line;
    };
    struct Shown {
        std::unique_ptr<libretrodroid::Picture> picture;
        Pixels pixels;
        bool asked = false, none = false;
        uint64_t used = 0;
        float opacity = 0;
    };

    // What the buttons do.
    void move(int dx, int dy);
    void accept();
    void back();
    void changeTab(int by);
    /** On the search's tab, not yet in it. */
    void waitAtSearch();
    void nextView();
    void leap(int by);
    void useRow(PageView& view, int change);
    void slideTo(Row& row, int number);
    void pick(int choice);
    void pressKey(Keyboard& keyboard, bool search);
    void moveKey(Keyboard& keyboard, int dx, int dy, bool search);
    void write(const std::string& text);
    size_t mostLetters() const;
    void erase();
    void finishText();
    /** Where text goes: the keyboard over anything, or the search's. */
    Keyboard* writing();
    void search();
    const Game* focused() const;
    /** The page that the buttons are for, under a picker or a question too. */
    const PageView* pageShown() const;
    std::optional<Place> place() const;
    View viewOf(Place place) const { return views[size_t(place)]; }
    /** The games of the tab, null where there's none. */
    Grid* gamesGrid();
    std::vector<int>* gamesShown();
    void showSystem(const std::string& system);
    void fillSystem();
    void stay(Grid& grid, const std::vector<int>& before, const std::vector<int>& after, const Library& old);

    // Drawing.
    void drawTab();
    void drawTabContent(const Box& area);
    void drawHeader();
    void drawHome(const Box& area);
    void drawGames(const Box& area, Grid& grid, const std::vector<int>& games, Place place, const std::string& title, const std::string& detail);
    void drawList(const Box& area, Grid& grid, const std::vector<int>& games, bool withArtwork, bool active);
    /** [least]: of a tile, across. [top]: what's over the first ones. */
    void drawTiles(const Box& area, Grid& grid, const std::vector<int>& games, float least, float top, bool active);
    /** [shown]: how much of what scrolls is seen at once. */
    void drawScrollbar(const Box& place, const Glide& glide, float shown);
    void drawSystems(const Box& area);
    void drawSearch(const Box& area);
    void drawSettings(const Box& area);
    void drawPage(const Box& area, PageView& view, bool active);
    /** Over [area]: the page's gamepad. Returns what's left for the rows. */
    Box drawGamepad(const Box& area, PageView& view);
    void drawRow(const Box& box, const Row& row, bool focus, float grow);
    void drawSwitch(float right, float middle, bool on, bool focus, float opacity);
    void drawWarning(const Box& box, const Row& row, float size);
    void drawButton(const Box& box, const Row& row, bool focus);
    void drawCard(const Box& box, const Row& row, bool focus);
    /** A state's. */
    void drawPreview(const Box& box, const Row& row, Color color, float shown);
    /** The elements move from one step to the next; what's behind them doesn't. */
    void drawSetup(PageView& view, bool active);
    void drawSetupStep(PageView& view, bool active);
    void drawSetupCard(const Box& box, const Row& row, bool focus);
    void drawPopup(PageView& view, const std::function<void()>& close);
    /** Behind everything, with the tint. [color]: the window's, or how it is over a game. */
    void drawBackground(Color color);
    void drawMenu();
    /** Of what's in the game's menu, in the middle of the screen. */
    float menuWidth() const;
    /** From the window's edges to what's in it, also in the bars. */
    float menuMargin() const;
    /** Of the bars at the top and the bottom. */
    Color barColor() const;
    void drawTextPopup();
    void drawKeyboard(const Box& box, Keyboard& keyboard, bool active, bool search);
    void drawTyped(const Box& box, const Keyboard& keyboard, const std::string& hint, bool withIcon, bool active);
    void drawFooter();
    /** The time and the battery. */
    void drawStatus(float middle, float right);
    void drawToast();
    void drawTile(const Game& game, const Box& box, float zoom, bool focus, int nameLines);
    /** [size]: without the zoom. */
    void drawArtwork(const Game& game, const Box& box, float size, float round);
    void drawHero(const Game& game, const Box& box, float zoom, bool focus);
    void drawNothing(const Box& area, const std::string& text);
    /** Why there are no games, and the button to say where they are. */
    void drawNoGames(const Box& area);
    void drawTitle(float x, float y, const std::string& title, const std::string& detail);
    /** What a key has written on it, for one of a gamepad's buttons. */
    std::vector<std::string> keysOf(const std::string& button);
    float glyphWidth(const std::string& button, float high);
    /** Returns how wide it is. */
    float drawGlyph(const std::string& button, float x, float middle, float high, Color color);
    /** [size]: without the zoom, if there's one. Returns how solid it is: 0, it isn't there yet. */
    float drawPicture(const std::string& name, const Box& box, Color tint = WHITE, float round = 0, std::pair<float, float> size = {});
    /** The loading animation (native/shared/src/loading): only its bar, or the raccoon over it, as wide as [box]. */
    /** [done]: as in setActivity(). */
    void drawLoadingBar(const Box& bar, float done = -1);
    void drawLoading(const Box& box, float done = -1);
    void drawIcon(const std::string& name, const Box& box, Color color) { drawPicture("icon:" + name, box, color); }
    void outline(const Box& box, float round, float opacity = 1);
    /** Sets the page's places for this width. Returns its height. */
    float layOut(PageView& view, float wide);
    static float eased(float amount) { return 1 - (1 - amount) * (1 - amount); }
    void glide(Glide& glide);
    void animate(Grid& grid);
    /** What [draws] draws, on its way in. */
    void entering(Entrance& entrance, const std::function<void()>& draws);
    void hit(const Box& box, std::function<void()> focus, std::function<void()> does = {});
    void scrolls(const Box& box, Glide& glide, bool sideways, float line = 60);
    const std::vector<std::vector<Key>>& keysOf(const Keyboard& keyboard, bool search);
    std::vector<std::pair<std::string, std::string>> hints() const;
    void freePictures();
    /** For warnings, over the window's color. */
    Color red() const;
    /** Of the game's menu, over its picture. */
    Color overGame() const;
    /** [color] with what the tint adds to the window's, where it's the strongest. */
    Color withTint(Color color) const;
    /** Of what's over the page, like a menu; white has no room for a tint. */
    Color panelColor() const { return look.dark ? withTint(look.raised) : look.raised; }
    Color soft(float amount) const { return faded(look.dark ? WHITE : BLACK, amount); }

    Host& host;
    /** From the screen's pixels. */
    void toUnits(float& x, float& y) const;

    Canvas canvas;
    Look look;
    Library library;
    std::vector<Category> categories;
    std::array<View, PLACES> views {};
    std::string buttons = "generic", clock, activity;
    int battery = -1;
    /** Of the loading animation, in seconds. */
    double loadingTime = 0;
    float activityDone = -1;
    std::vector<std::string> activityLongest;
    /** The mouse or a finger was used after the buttons. */
    bool pointed = false;

    Tab tab = Tab::Home;
    bool onTabs = false;
    /** What was last drawn of the library, and how what's there now comes in. */
    std::optional<std::pair<Tab, std::string>> drawnTab;
    Entrance tabEntrance;
    /** Behind the title of the tab: where it is, and where it was when the tab changed. */
    Box tabMark, tabMarkBefore;
    /** The user came to the search from the tab beside, maybe on the way to another one: its keyboard would take the keys that change tabs. */
    bool passing = false;
    std::vector<Strip> strips;
    int strip = 0;
    bool followStrip = false;
    Glide homeScroll;
    std::vector<int> allGames, systemGames, found;
    std::string system;
    Grid allGrid, favoritesGrid, systemGrid, systemsGrid, foundGrid;
    Keyboard searchKeys;
    bool onResults = false;
    int category = 0;
    /** The one that the settings' page is of. */
    int pageCategory = 0;
    bool onPage = false;
    PageView settings, menu, popup, picker;
    /** The step that a question of the setup goes over. */
    std::optional<PageView> setupBehind;
    /** The row whose choices the picker shows. */
    Row picking;
    struct Asked {
        std::string title;
        size_t most;
        std::function<void(std::string)> done;
        char between;
        Keyboard keyboard;
        Entrance opening = OPENING;
    };
    std::optional<Asked> asked;
    std::string toastText;
    std::chrono::steady_clock::time_point toastStart {}, toastEnd {};
    bool inGame = false;

    app::Controls::GamepadState gamepad;
    bool testing = false;
    /** How long back has been held in the test. */
    std::optional<std::chrono::steady_clock::time_point> backHeld;
    std::string lastDevice;

    std::map<std::string, Shown> pictures;
    /** By name: which one of them was drawn last, of all its sizes. */
    std::map<std::string, std::string> lastSizes;
    std::pair<unsigned, unsigned> windowSize;
    /** For how much longer the window counts as changing its size, in seconds. */
    float resizing = 0;
    uint64_t frame = 0;
    std::vector<Hit> hits;
    std::vector<ScrollArea> areas;

    struct Held {
        float x, y, lastX, lastY;
        bool dragged = false;
        Glide* glide = nullptr;
        bool sideways = false;
        std::function<void(float x)> slide = {};
    };
    std::optional<Held> held;
    /** Of the last slider drawn. */
    Box sliderBar {};
    bool changed = true, moving = false;
    float step = 0;
    std::chrono::steady_clock::time_point lastDraw {};
};

} // namespace bigscreen
