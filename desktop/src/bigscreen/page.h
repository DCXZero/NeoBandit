// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "canvas.h"

namespace bigscreen {

struct Choice {
    std::string text, detail = {};
    /** Not see-through: a dot of it is next to the text. */
    Color color = 0;
};

/** One line of a page. Its functions run on the app's thread. */
struct Row {
    enum class Kind { Action, Switch, Choice, Slider, Heading, Note } kind = Kind::Action;
    std::string text, detail = {}, value = {}, icon = {};
    /** A picture's name (see Host), for a state's; "none": an empty place for one. */
    std::string picture = {};
    std::vector<Choice> choices = {};
    /** Of the choices; a switch's 0 or 1; a slider's number. */
    int chosen = 0;
    int least = 0, most = 100, step = 1;
    std::string unit = {};
    bool disabled = false, danger = false;
    /** The one of the list in use. */
    bool marked = false;
    /** It leads to another page. */
    bool more = false;
    /** In the page's second column, where there's room for two. */
    bool second = false;
    std::function<void()> does = {};
    std::function<void(int)> set = {};
    /** For the gamepad's left button, as Page::optionsText says. */
    std::function<void()> options = {};

    bool canFocus() const { return kind != Kind::Heading && kind != Kind::Note; }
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
};

} // namespace bigscreen
