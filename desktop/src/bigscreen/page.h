// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <array>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "canvas.h"

namespace bigscreen {

struct Choice {
    std::string text, detail = {};
    /** Not see-through: a dot of it is next to the text. */
    Color color = 0;
};

/** What the drawing of a gamepad needs, as the pictures "gamepad:body" and "gamepad:stick" are: in the units of the first. */
struct GamepadShapes {
    using Shape = std::vector<Point>;
    Box body;
    /** By SDL's number. */
    std::map<int, Shape> buttons;
    std::array<Shape, 2> triggers;
    std::array<Point, 2> sticks;
    /** Around its middle. */
    Shape stick;
    float stickSize = 0, stickMoves = 0;
    /** Bottom, right, left, top. */
    std::array<Point, 4> face;
    float faceSize = 0;
};

/** A gamepad next to a page's rows, that does what the real one does. */
struct GamepadView {
    /** Controls::Gamepad::id. */
    std::string id;
    std::shared_ptr<const GamepadShapes> shapes;
    struct Label {
        std::string text;
        /** Instead of the text, around its middle: some fonts have PlayStation's in odd sizes. */
        GamepadShapes::Shape line = {};
        bool closed = false;
        /** A cross needs another. */
        GamepadShapes::Shape other = {};
    };
    std::array<Label, 4> labels = {};
    bool connected = false;
};

/** One line of a page. Its functions run on the app's thread. */
struct Row {
    enum class Kind { Action, Switch, Choice, Slider, Heading, Note } kind = Kind::Action;
    std::string text, detail = {}, value = {}, icon = {};
    /** A picture's name (see Host), for a state's; "none": an empty place for one. */
    std::string picture = {};
    std::vector<Choice> choices = {};
    /** Of the choices; a switch's 0 or 1; a slider's number (shown as the choice of that number, if it has them). */
    int chosen = 0;
    int least = 0, most = 100, step = 1;
    std::string unit = {};
    bool disabled = false, danger = false;
    /** With danger, a note about something to know, with nothing to lose: yellow. */
    bool caution = false;
    /** A note about something that goes on: it has the loading bar. */
    bool busy = false;
    /** A note that's as clear as the rest. */
    bool strong = false;
    /** The one of the list in use. */
    bool marked = false;
    /** A file that's there: a green check instead of its value. */
    bool found = false;
    /** For a list's values to start one under the other, and its checks to be in the middle of them: the longest of them. */
    std::string longest = {};
    /** A switch that only selects it, for something else. */
    bool check = false;
    /** It leads to another page. */
    bool more = false;
    /** In the page's second column, where there's room for two. */
    bool second = false;
    std::function<void()> does = {};
    std::function<void(int)> set = {};
    /** Its gamepad's buttons, as in Bindings: the GamepadView shows where they are. */
    std::vector<int> codes = {};
    /** The gamepad or keyboard it's about: it has a dot when that one is used. */
    std::string device = {};
    /** For the gamepad's left button, as Page::optionsText says. */
    std::function<void()> options = {};
    /** What it is in a setup's page. A notice has its title in [value], and [text] is its button's. */
    enum class Part { None, Card, Color, Switch, Button, Primary, Notice, Previous, Skip, Next } part = Part::None;
    /** Of a Card without a picture: the page's, what's on it and texts, for a drawing of the theme. Of a Color: its own. */
    std::vector<Color> colors = {};

    bool canFocus() const { return kind != Kind::Heading && kind != Kind::Note; }
};

/** One of the steps of the first-launch setup, all over the screen. */
struct Setup {
    int step = 0, steps = 1;
    /** Back does something. */
    bool back = false;
};

struct Page {
    std::string title = {}, subtitle = {};
    /** Next to its title: a picture's name, and that of another for when there isn't one. */
    std::string picture = {}, otherPicture = {};
    std::vector<Row> rows = {};
    /** The row to start on; -1: where it was, or the first. */
    int start = -1;
    std::string optionsText = {};
    /** In a game: its picture isn't darkened, to see what the page changes in it. */
    bool clear = false;
    /** Its rows are pictures side by side, with their texts under them. */
    bool cards = false;
    /** In the game's menu: long names, or two columns, that need more room. */
    bool wide = false;
    /** A question or some news: its rows are buttons side by side, under its notes. */
    bool dialog = false;
    /** What the app is, over the whole panel: its picture, name and notes, its buttons at the bottom, and the last note under them. */
    bool about = false;
    /** The app is busy: the loading animation, under its title. */
    bool busy = false;
    /** With how much is done of what goes on (setActivity()). */
    bool counts = false;
    std::optional<GamepadView> gamepad = {};
    std::optional<Setup> setup = {};
};

} // namespace bigscreen
