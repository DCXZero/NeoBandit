// SPDX-License-Identifier: GPL-3.0-or-later

#include "layout.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace lemuroid::touch {

namespace {

using namespace button;

constexpr float PI = 3.14159265358979f;

// ---- Sizes (dp unless said otherwise; see SIZING.md) ----

/** The biggest dial at Size 1.0x. Portrait has room below the game. */
constexpr float DIAL_PORTRAIT = 200, DIAL_LANDSCAPE = 160;
/** Fast-forward, turbo, keypad and menu, at Size 1.0x. */
constexpr float FUNCTION_BUTTON = 53;
/** The smallest sizes, at any Size setting: a 22 mm dial, 6.5 mm function buttons. */
constexpr float MIN_DIAL = 148, MIN_FUNCTION_BUTTON = 49;
/** Space between two function buttons, in button sizes. */
constexpr float FUNCTION_GAP = 0.15f;
/** Around each side, and around each control in its place. */
constexpr float PADDING = 4;
/** Start, Select...: the function buttons' size, but not under this part of the buttons around the dial. */
constexpr float MIN_SYSTEM_SCALE = 0.75f;
/** Dials whose heights differ less than this (in dials) line up exactly. */
constexpr float ALIGN_TOLERANCE = 0.25f;
/** The most a dial is let down into free space under it, in dials. */
constexpr float MAX_DIAL_DROP = 1.0f / 3.0f;
/** The dial a plain controller would get, which the function buttons are sized after, in dials. */
constexpr float REFERENCE_WIDTH = 1.025f, REFERENCE_HEIGHT = 1.35f;
constexpr float FUNCTION_ROW_SPACING = 0.1f;

/** How far landscape controls may reach over the game picture. */
constexpr float LANDSCAPE_OVERLAP = 16;
/** How far the DS's and 3DS's landscape picture reaches under each side of the controls. */
constexpr float PICTURE_OVERLAP = 48;
constexpr float DEFAULT_ASPECT_RATIO = 4.0f / 3.0f;
/** Landscape screens shorter than this are phones; wider ones with this room beside a 4:3 picture too. */
constexpr float PHONE_LANDSCAPE_HEIGHT = 480, MIN_LANDSCAPE_ROOM = 120;
/** The narrowest a landscape side limited by [Screen::sideMaxFraction] gets. */
constexpr float MIN_LANDSCAPE_SIDE = 170;
/** The most of a portrait screen's height the controls take. */
constexpr float PORTRAIT_MAX_HEIGHT = 0.55f;

constexpr float KEYPAD_KEY = 44, KEYPAD_GAP = 8;

/** Size of a button around the dial, in dials: twelve fit around it. */
const float SECONDARY = std::sin(PI / 12) / (1 - std::sin(PI / 12));

// ---- What each controller has ----

struct Face {
    int id;
    const char* label = "";
    Icon icon = Icon::None;
};

/** Something at an angle around the dial (0 right, 90 up). */
struct Around {
    enum class Type { Button, Stick, Cross, Faces, Space };
    Type type = Type::Button;
    float angle = 90;
    /** Landscape's own angle; the outer side there covers less of the picture. */
    std::optional<float> landscapeAngle;
    int id = 0;
    const char* label = "";
    Icon icon = Icon::None;
    float scale = 1;
    /** Start, Select...: rarely pressed, so they have the function buttons' size. */
    bool system = false;
    /** Stays level with the other side's when the dial is let down (with none there, it goes down too). */
    bool lifted = false;
    Direction direction = Direction::LeftStick;
    /** A cross's; the Nintendo 64's C-buttons have none. */
    bool diagonals = true;
    /** A small dial of buttons. */
    std::vector<Face> faces;
    /** Turns back this many times with the dial's rotation. */
    float counterRotation = 0;
    /** Fingers slide onto it. */
    bool slides = false;
};

struct Side {
    enum class Dial { Cross, Buttons, SixButtons };
    Dial dial = Dial::Cross;
    Direction direction = Direction::Dpad;
    std::vector<Face> faces;
    float rotation = 0;
    bool composites = true;
    std::vector<Around> around;
};

struct Definition {
    Side left, right;
    /** Sticks under the circles: the function row goes up beside them. */
    bool sticks = false;
    bool touchscreen = false;
    /** Buttons are labelled after what they send to the game. */
    bool labelsFollowRemaps = false;
};

float selectAngle(int position) { return 120.0f - 30.0f * position; }
float startAngle(int position) { return 60.0f + 30.0f * position; }

Around system(int id, Icon icon, float angle, std::optional<float> landscapeAngle) {
    Around a;
    a.angle = angle;
    a.landscapeAngle = landscapeAngle;
    a.id = id;
    a.icon = icon;
    a.system = true;
    a.lifted = true;
    return a;
}

/** Position 0 is the outer side of the top, 1 straight above the dial, 2 the inner side. */
Around select(int position, int landscape = -1, Icon icon = Icon::Select) {
    return system(SELECT, icon, selectAngle(position),
                  landscape < 0 ? std::nullopt : std::optional(selectAngle(landscape)));
}

Around start(int position, int landscape = -1) {
    return system(START, Icon::Start, startAngle(position),
                  landscape < 0 ? std::nullopt : std::optional(startAngle(landscape)));
}

Around shoulder(int id, const char* label, float angle) {
    Around a;
    a.angle = angle;
    a.id = id;
    a.label = label;
    a.slides = true;
    return a;
}

/** A labelled switch of the console (Atari 2600): the size of Start and Select. */
Around consoleSwitch(int id, const char* label, float angle) {
    Around a;
    a.angle = angle;
    a.id = id;
    a.label = label;
    a.system = true;
    return a;
}

Around stick(Direction direction) {
    Around a;
    a.type = Around::Type::Stick;
    a.angle = direction == Direction::LeftStick ? -80.0f : -100.0f;
    a.id = direction == Direction::LeftStick ? L3 : R3;
    a.scale = 2;
    a.direction = direction;
    return a;
}

/** A second d-pad, on the right stick. */
Around rightCross() {
    Around a;
    a.type = Around::Type::Cross;
    a.angle = -100;
    a.scale = 2;
    a.direction = Direction::RightStick;
    return a;
}

/** Keeps the room of the other side's button, so both dials get the same size and height. */
Around space() {
    Around a;
    a.type = Around::Type::Space;
    a.angle = 120;
    return a;
}

const Around L = shoulder(L1, "L", 120), R = shoulder(R1, "R", 60);
const Around PS_L1 = shoulder(L1, "L1", 90), PS_L2 = shoulder(L2, "L2", 120);
const Around PS_R1 = shoulder(R1, "R1", 90), PS_R2 = shoulder(R2, "R2", 60);

const std::vector<Face> ABXY = {{A, "A"}, {B, "B"}, {Y, "Y"}, {X, "X"}};
const std::vector<Face> PLAYSTATION = {
        {A, "", Icon::Circle}, {B, "", Icon::Cross}, {Y, "", Icon::Square}, {X, "", Icon::Triangle}};

Side cross(std::vector<Around> around, Direction direction = Direction::Dpad) {
    Side side;
    side.direction = direction;
    side.around = std::move(around);
    return side;
}

Side faces(std::vector<Face> buttons, float rotation, std::vector<Around> around) {
    Side side;
    side.dial = Side::Dial::Buttons;
    side.faces = std::move(buttons);
    side.rotation = rotation;
    side.around = std::move(around);
    return side;
}

/** Two rows of three, the top one first. */
Side sixButtons(std::vector<Face> buttons) {
    Side side;
    side.dial = Side::Dial::SixButtons;
    side.faces = std::move(buttons);
    return side;
}

/** Second buttons first: the right one of two is the first. */
std::vector<Face> pair(const char* right, const char* left) { return {{A, right}, {B, left}}; }

std::map<std::string, Definition> makeDefinitions() {
    const auto leftStick = stick(Direction::LeftStick), rightStick = stick(Direction::RightStick);
    std::map<std::string, Definition> all;

    all["GB"] = {.left = cross({select(2, 0)}), .right = faces(pair("A", "B"), -30, {start(2, 0)})};
    all["NES"] = {.left = cross({select(2, 0)}), .right = faces(pair("A", "B"), 0, {start(2, 0)})};
    all["GBA"] = {.left = cross({L, select(2, 1)}), .right = faces(pair("A", "B"), -30, {R, start(2, 1)})};
    all["SNES"] = {.left = cross({L, select(2, 1)}), .right = faces(ABXY, 0, {R, start(2, 1)})};
    all["MELONDS"] = {
            .left = cross({L, select(2, 1)}), .right = faces(ABXY, 0, {R, start(2, 1)}), .touchscreen = true};
    all["NINTENDO_3DS"] = {.left = cross({L, select(2, 1), leftStick}),
                           .right = faces(ABXY, 0, {R, start(2, 1)}),
                           .sticks = true,
                           .touchscreen = true};
    all["PSP"] = {.left = cross({L, select(2, 1), leftStick}),
                  .right = faces(PLAYSTATION, 0, {R, start(2, 1)}),
                  .sticks = true};
    all["PSX"] = {.left = cross({PS_L1, PS_L2, select(2)}), .right = faces(PLAYSTATION, 0, {PS_R1, PS_R2, start(2)})};
    all["PSX_DUALSHOCK"] = {.left = cross({PS_L1, PS_L2, select(2), leftStick}),
                            .right = faces(PLAYSTATION, 0, {PS_R1, PS_R2, start(2), rightStick}),
                            .sticks = true};

    // L and R are its triggers.
    all["DREAMCAST"] = {.left = cross({shoulder(L2, "L", 120), leftStick}),
                        .right = faces({{A, "B"}, {B, "A"}, {Y, "X"}, {X, "Y"}}, 0, {shoulder(R2, "R", 60), start(2, 1)}),
                        .sticks = true};

    // The C-buttons are the right stick.
    Around cButtons = rightCross();
    cButtons.diagonals = false;
    all["N64"] = {.left = cross({leftStick, L, shoulder(L2, "Z", 60)}),
                  .right = faces({{B, "A"}, {Y, "B"}, {L2, "Z"}}, 90, {R, start(2), cButtons}),
                  .sticks = true};

    // A, B, C from left to right. Mode is only on the pad with six buttons.
    all["GENESIS_3"] = {.left = cross({space()}),
                        .right = faces({{A, "C"}, {B, "B"}, {Y, "A"}}, -30, {start(2, 0)})};
    all["GENESIS_6"] = {.left = cross({select(0), start(1)}),
                        .right = sixButtons({{L1, "X"}, {X, "Y"}, {R1, "Z"}, {Y, "A"}, {B, "B"}, {A, "C"}})};
    all["ARCADE_6"] = {.left = cross({select(0, -1, Icon::Coin), start(1)}, Direction::DpadAndLeftStick),
                       .right = sixButtons({{Y, "A"}, {X, "B"}, {L1, "C"}, {B, "D"}, {A, "E"}, {R1, "F"}})};
    all["ARCADE_4"] = {.left = cross({select(2, 0, Icon::Coin)}, Direction::DpadAndLeftStick),
                       .right = faces({{A, "B"}, {B, "A"}, {Y, "C"}, {X, "D"}}, 0, {start(2, 0)}),
                       .labelsFollowRemaps = true};

    Side joystickButton = faces({{B, ""}}, 0,
                                {consoleSwitch(START, "RESET", 60), consoleSwitch(SELECT, "SELECT", 120)});
    joystickButton.composites = false;
    all["ATARI2600"] = {.left = cross({consoleSwitch(L1, "DIFF.A", 120), consoleSwitch(L2, "DIFF.B", 60)}),
                        .right = joystickButton};
    all["ATARI7800"] = {.left = cross({consoleSwitch(SELECT, "SELECT", 120), consoleSwitch(X, "RESET", 60)}),
                        .right = faces(pair("2", "1"), 0, {consoleSwitch(START, "PAUSE", 60)})};
    // The rest of its number keypad is a button of the app; most games start with 1 or 2.
    all["COLECOVISION"] = {.left = cross({consoleSwitch(Y, "1", 120)}),
                           .right = faces(pair("R", "L"), 0, {consoleSwitch(X, "2", 60)})};
    // Select: Pause. Start: Start.
    all["ATARI5200"] = {.left = cross({select(2, 0)}), .right = faces(pair("1", "2"), 0, {start(2, 0)})};
    // Select swaps the two controllers, which some games need.
    all["INTELLIVISION"] = {.left = cross({select(2, 0)}),
                            .right = faces({{B, "R"}, {A, "L"}, {Y, "TOP"}}, 30, {start(2, 0)})};
    all["VECTREX"] = {.left = cross({}), .right = faces({{A, "1"}, {B, "2"}, {Y, "4"}, {X, "3"}}, 0, {})};
    all["SMS"] = {.left = cross({space()}), .right = faces(pair("2", "1"), 0, {start(2, 0)})};
    all["GG"] = {.left = cross({space()}), .right = faces(pair("2", "1"), -30, {start(2, 0)})};
    all["NGP"] = {.left = cross({space()}), .right = faces(pair("B", "A"), -30, {start(2, 0)})};
    all["PCE"] = {.left = cross({select(2, 0)}), .right = faces(pair("I", "II"), 0, {start(2, 0)})};
    all["LYNX"] = {.left = cross({shoulder(L1, "OPTION 1", 120), shoulder(R1, "OPTION 2", 60)}),
                   .right = faces(pair("A", "B"), -15, {start(2, 0)})};

    Around keyboard;
    keyboard.angle = -120;
    keyboard.id = L3;
    keyboard.icon = Icon::Keyboard;
    keyboard.counterRotation = 2;
    all["DOS"] = {.left = cross({PS_L1, PS_L2, select(2), leftStick, keyboard}),
                  .right = faces(ABXY, 0, {PS_R1, PS_R2, start(2), rightStick}),
                  .sticks = true};
    // Its second d-pad is four buttons.
    Around yButtons;
    yButtons.type = Around::Type::Faces;
    yButtons.angle = -80;
    yButtons.scale = 2;
    yButtons.faces = {{R1, "Y2"}, {L2, "Y3"}, {L1, "Y4"}, {R2, "Y1"}};
    all["WS_LANDSCAPE"] = {.left = cross({space(), yButtons}),
                           .right = faces(pair("A", "B"), -30, {start(2)}),
                           .sticks = true};
    // Held upright, its A and B are above.
    all["WS_PORTRAIT"] = {.left = cross({shoulder(L1, "A", 120)}),
                          .right = faces({{A, "X3"}, {B, "X4"}, {Y, "X1"}, {X, "X2"}}, 0,
                                         {shoulder(R1, "B", 60), start(2, 1)})};
    all["VIRTUALBOY"] = {.left = cross({L, select(2, 1)}),
                         .right = faces(pair("A", "B"), -30, {R, start(2, 1), rightCross()}),
                         .sticks = true};
    all["POKEMINI"] = {.left = cross({shoulder(L1, "SHAKE", 120)}),
                       .right = faces(pair("A", "B"), -30, {shoulder(R1, "C", 60)})};
    return all;
}

const std::map<std::string, Definition>& definitions() {
    static const auto all = makeDefinitions();
    return all;
}

// ---- Working it out ----

float lerp(float from, float to, float t) { return from + (to - from) * t; }

/** Where [around] goes around a dial of size 1 centred on 0,0. */
Rect placeAround(const Around& around, float rotation, float systemScale, bool landscape) {
    float angle = landscape && around.landscapeAngle ? *around.landscapeAngle : around.angle;
    angle += rotation * (1 - around.counterRotation);
    const float size = SECONDARY * (around.system ? systemScale : around.scale);
    const float distance = 0.5f * (1 + size);
    const float x = distance * std::cos(angle * PI / 180), y = -distance * std::sin(angle * PI / 180);
    return {x - size / 2, y - size / 2, x + size / 2, y + size / 2};
}

/** The room a side's circles take, for a dial of size 1 centred on 0,0. */
Rect circlesRect(const Side& side, float rotation, float systemScale, bool landscape) {
    Rect all = {-0.5f, -0.5f, 0.5f, 0.5f};
    for (const auto& around : side.around) {
        Rect r = placeAround(around, rotation, systemScale, landscape);
        all = {std::min(all.left, r.left), std::min(all.top, r.top), std::max(all.right, r.right),
               std::max(all.bottom, r.bottom)};
    }
    return all;
}

Rect inset(const Rect& r, float by) { return {r.left + by, r.top + by, r.right - by, r.bottom - by}; }

Spot spotAt(const Rect& control, Point anchor, float size) {
    Spot spot;
    spot.anchor = anchor;
    spot.radius = size;
    const float side = control.width(), px = side * size, reach = (side - px) / 2;
    const float x = control.centerX() + anchor.x * reach, y = control.centerY() + anchor.y * reach;
    spot.rect = {x - px / 2, y - px / 2, x + px / 2, y + px / 2};
    return spot;
}

Point direction(float radians, float distance = 1) {
    return {distance * std::cos(radians), distance * std::sin(radians)};
}

/** How big each of [count] circles inside another one is, in its size. */
float sizeInside(int count) {
    const float s = std::sin(PI / static_cast<float>(std::max(count, 2)));
    return s / (1 + s);
}

constexpr float COMPOSITE_SIZE = 0.1f, COMPOSITE_DISTANCE = 0.85f;
/** Two buttons leave two half-moons free: the spots that press both go in the middle of those. */
constexpr float TWO_BUTTONS_COMPOSITE_DISTANCE = 0.6f / (1 - COMPOSITE_SIZE);

void addFaces(Control& control, const std::vector<Face>& faces, float rotationDegrees, bool composites) {
    const int count = static_cast<int>(faces.size());
    const float rotation = rotationDegrees * PI / 180, step = 2 * PI / static_cast<float>(count);
    for (int i = 0; i < count; i++) {
        const Point at = count == 1 ? Point{} : direction(rotation + step * static_cast<float>(i));
        Spot spot = spotAt(control.rect, at, sizeInside(count));
        spot.buttons = mask(faces[i].id);
        spot.label = faces[i].label;
        spot.icon = faces[i].icon;
        control.spots.push_back(std::move(spot));
    }
    if (!composites || count < 2) return;
    const float distance = count == 2 ? TWO_BUTTONS_COMPOSITE_DISTANCE : COMPOSITE_DISTANCE;
    for (int i = 0; i < count; i++) {
        Spot spot = spotAt(control.rect, direction(rotation + step * (static_cast<float>(i) + 0.5f), distance),
                           COMPOSITE_SIZE);
        spot.buttons = mask(faces[i].id) | mask(faces[(i + 1) % count].id);
        spot.composite = true;
        control.spots.push_back(std::move(spot));
    }
}

/** Two rows of three, rising a little to the right, as fractions of the control. */
void addSixButtons(Control& control, const std::vector<Face>& faces, float rotationDegrees) {
    constexpr float SIZE = 0.32f, SPACING = 0.335f, ROW_OFFSET = 0.185f, RISE = 0.05f;
    const float rotation = rotationDegrees * PI / 180, c = std::cos(rotation), s = std::sin(rotation);
    std::array<Point, 6> centers;
    float extent = 0;
    for (int i = 0; i < 6; i++) {
        const float column = static_cast<float>(i % 3 - 1);
        const float x = column * SPACING, y = (i < 3 ? -ROW_OFFSET : ROW_OFFSET) - column * RISE;
        centers[i] = {x * c - y * s, x * s + y * c};
        extent = std::max({extent, std::abs(centers[i].x) + SIZE / 2, std::abs(centers[i].y) + SIZE / 2});
    }
    // Turned, its corners reach further out: then it's all made smaller, to stay inside.
    const float fit = extent > 0.5f ? 0.5f / extent : 1.0f, size = SIZE * fit;
    for (int i = 0; i < 6 && i < static_cast<int>(faces.size()); i++) {
        const float reach = (1 - size) / 2;
        Spot spot = spotAt(control.rect, {centers[i].x * fit / reach, centers[i].y * fit / reach}, size);
        spot.buttons = mask(faces[i].id);
        spot.label = faces[i].label;
        control.spots.push_back(std::move(spot));
    }
    control.rows = true;
}

void addDirections(Control& control, bool alternateIcons) {
    constexpr uint32_t buttons[] = {mask(RIGHT), mask(DOWN), mask(LEFT), mask(UP)};
    const Icon icons[] = {alternateIcons ? Icon::AltRight : Icon::Right, alternateIcons ? Icon::AltDown : Icon::Down,
                          alternateIcons ? Icon::AltLeft : Icon::Left, alternateIcons ? Icon::AltUp : Icon::Up};
    for (int i = 0; i < 4; i++) {
        Spot spot = spotAt(control.rect, direction(PI / 2 * static_cast<float>(i)), sizeInside(4));
        spot.buttons = buttons[i];
        spot.icon = icons[i];
        control.spots.push_back(std::move(spot));
    }
    if (!control.diagonals) return;
    for (int i = 0; i < 4; i++) {
        Spot spot = spotAt(control.rect, direction(PI / 2 * (static_cast<float>(i) + 0.5f), COMPOSITE_DISTANCE),
                           COMPOSITE_SIZE);
        spot.buttons = buttons[i] | buttons[(i + 1) % 4];
        spot.composite = true;
        control.spots.push_back(std::move(spot));
    }
}

Control singleButton(int key, const Rect& rect, int id, Icon icon, const char* label) {
    Control control;
    control.key = key;
    control.rect = rect;
    Spot spot;
    spot.buttons = mask(id);
    spot.radius = 1;
    spot.rect = rect;
    spot.icon = icon;
    spot.label = label;
    control.spots.push_back(std::move(spot));
    return control;
}

/** One side's sizes, in pixels. */
struct Solved {
    const Side* side = nullptr;
    bool left = true;
    float rotation = 0;
    /** The circles' room for a dial of size 1. */
    Rect circles;
    /** Space under the circles that lines up both dials, and how far this one is let down, in dials. */
    float raise = 0, drop = 0;
    std::vector<int> functions;

    float contentWidth(float dial, float functionButton) const {
        return std::max(std::round(circles.width() * dial), rowWidth(functionButton));
    }
    float rowWidth(float button) const {
        if (functions.empty()) return 0;
        const auto count = static_cast<float>(functions.size());
        return count * button + (count - 1) * std::round(button * FUNCTION_GAP);
    }
};

class Solver {
public:
    Solver(const Definition& definition, const Screen& screen) : definition_(definition), screen_(screen) {
        const auto& settings = screen.settings;
        const float scale = lerp(MIN_SCALE, MAX_SCALE, settings.scale);
        padding_ = px(PADDING);
        marginX_ = px(MAX_MARGINS * settings.marginX);
        marginY_ = px(MAX_MARGINS * settings.marginY);
        minDial_ = px(MIN_DIAL);
        minFunction_ = px(MIN_FUNCTION_BUTTON);
        maxDial_ = std::max(px((screen.landscape ? DIAL_LANDSCAPE : DIAL_PORTRAIT) * scale), minDial_);
        maxFunction_ = std::max(px(FUNCTION_BUTTON * scale), minFunction_);
        const auto lifted = [](const Side& side) { return std::ranges::any_of(side.around, &Around::lifted); };
        level_ = lifted(definition.left) && lifted(definition.right);

        // Beside a stick under the circles the function row goes up a bit, in the outer corner.
        spacing_ = !definition.sticks ? FUNCTION_ROW_SPACING : screen.landscape ? -0.1f : -0.3f;

        left_.side = &definition.left;
        left_.rotation = settings.rotation * MAX_ROTATION;
        if (screen.fastForwardButton) left_.functions.push_back(FAST_FORWARD);
        if (screen.turboButton) left_.functions.push_back(TURBO);
        right_.side = &definition.right;
        right_.left = false;
        right_.rotation = -settings.rotation * MAX_ROTATION;
        if (definition.touchscreen && !definition.sticks) {
            // DS: closing the console and, beside Menu, the microphone (L3 and L2: see Input::setMelonDsButtons).
            right_.functions = {L3, L2};
        }
        if (screen.keypadButton) right_.functions.push_back(KEYPAD);
        right_.functions.push_back(MENU);
    }

    Layout solve() {
        // Start and Select's size depends on the dial, and the dial on the room around it (them
        // included): a few rounds settle it.
        float systemScale = 0.9f;
        for (int round = 0; round < 12; round++) {
            measure(systemScale);
            size();
            const float next = std::clamp(function_ / (dial_ * SECONDARY), MIN_SYSTEM_SCALE, 1.0f);
            if (std::abs(next - systemScale) < 0.001f) break;
            systemScale = next;
        }
        systemScale_ = systemScale;
        measure(systemScale);
        size();

        Layout layout;
        layout.touchscreen = definition_.touchscreen;
        const Rect left = place(left_, layout), right = place(right_, layout);
        const float w = screen_.width, h = screen_.height;
        if (!screen_.landscape) {
            const float top = std::min(left.top, right.top);
            layout.viewport = {0, screen_.topInset, w, top};
            layout.panels = {{0, top, w, h}};
        } else if (screen_.overGame) {
            layout.viewport = {0, screen_.topInset, w, h};
        } else {
            const float overlap = px(PICTURE_OVERLAP);
            layout.viewport = {left.right - overlap, screen_.topInset, right.left + overlap, h};
            layout.panels = {{0, 0, layout.viewport.left, h}, {layout.viewport.right, 0, w, h}};
        }
        return layout;
    }

private:
    float px(float dp) const { return std::round(dp * screen_.density); }

    float rowHeight(float button) const { return std::round(button * (1 + spacing_)); }

    void measure(float systemScale) {
        for (Solved* s : {&left_, &right_}) {
            s->circles = circlesRect(*s->side, s->rotation, systemScale, screen_.landscape);
        }
        // Both sides stand on the bottom of the screen: the one reaching less far under its dial is
        // raised until the dials line up. When the difference is big (a stick under one dial only),
        // the emptier side is let down into its free space instead, by up to MAX_DIAL_DROP.
        const float lowest = std::max(left_.circles.bottom, right_.circles.bottom);
        for (Solved* s : {&left_, &right_}) {
            const float difference = lowest - s->circles.bottom;
            s->drop = difference < ALIGN_TOLERANCE ? 0 : std::min(difference, MAX_DIAL_DROP);
            s->raise = difference - s->drop;
            // Start and Select don't go down with it, to stay level. One alone does, to be in reach.
            if (!level_) continue;
            for (const auto& around : s->side->around) {
                if (!around.lifted) continue;
                const Rect r = placeAround(around, s->rotation, systemScale, screen_.landscape);
                s->circles.top = std::min(s->circles.top, r.top - s->drop);
            }
        }
    }

    /** What a side needs with everything at its smallest, its margins included. */
    float floorWidth() const {
        float width = 0;
        for (const Solved* s : {&left_, &right_}) {
            width = std::max(width, std::max(std::ceil(s->circles.width() * minDial_), s->rowWidth(minFunction_)));
        }
        return width + marginX_ + 2 * padding_;
    }

    float floorHeight() const {
        float height = 0;
        for (const Solved* s : {&left_, &right_}) {
            height = std::max(height, std::ceil((s->circles.height() + s->raise) * minDial_));
        }
        return height + rowHeight(minFunction_) + marginY_ + 2 * padding_;
    }

    void size() {
        const float w = screen_.width, h = screen_.height;
        float maxWidth = w, maxHeight = h;
        if (!screen_.landscape) {
            // Short phones: the game keeps about half the screen, the controls get smaller.
            maxWidth = w / 2;
            maxHeight = std::min(h, std::max(h * PORTRAIT_MAX_HEIGHT, floorHeight()));
        } else if (screen_.overGame) {
            const float ratio = screen_.aspectRatio > 0 ? screen_.aspectRatio : DEFAULT_ASPECT_RATIO;
            const bool wide = h < px(PHONE_LANDSCAPE_HEIGHT) ||
                              (w - h * DEFAULT_ASPECT_RATIO) / 2 >= px(MIN_LANDSCAPE_ROOM);
            // Wide screens keep the controls to the room beside the picture; squarish ones (tablets)
            // have none, so there they keep their normal size.
            if (wide) maxWidth = std::max((w - h * ratio) / 2 + px(LANDSCAPE_OVERLAP), floorWidth());
        } else if (screen_.sideMaxFraction > 0) {
            maxWidth = std::max({w * screen_.sideMaxFraction, px(MIN_LANDSCAPE_SIDE), floorWidth()});
        }
        maxWidth = std::max(std::floor(std::min(maxWidth, w)) - marginX_ - 2 * padding_, 1.0f);
        maxHeight = std::max(std::floor(maxHeight) - marginY_ - 2 * padding_, 1.0f);
        sideWidth_ = maxWidth;

        // One size for the function buttons in every system, smaller only when there's no room.
        const float reference = std::min({maxDial_, maxWidth / REFERENCE_WIDTH,
                                          maxHeight / (REFERENCE_HEIGHT + SECONDARY * (1 + FUNCTION_ROW_SPACING))});
        function_ = std::min(maxFunction_, std::floor(reference * SECONDARY));
        for (const Solved* s : {&left_, &right_}) {
            if (s->functions.empty()) continue;
            const auto count = static_cast<float>(s->functions.size());
            function_ = std::min(function_, std::floor(maxWidth / (count + FUNCTION_GAP * (count - 1))));
        }
        function_ = std::max(function_, minFunction_);

        // Both dials get the size that fits both sides.
        dial_ = maxDial_;
        for (const Solved* s : {&left_, &right_}) {
            dial_ = std::min(dial_, maxWidth / s->circles.width());
            dial_ = std::min(dial_, std::max(maxHeight - rowHeight(function_), 0.0f) / (s->circles.height() + s->raise));
        }
        dial_ = std::max(std::floor(dial_), 1.0f);
    }

    /** Adds [s]'s controls to [layout]; returns the room the side takes, margins included. */
    Rect place(const Solved& s, Layout& layout) const {
        const float h = screen_.height, w = screen_.width;
        const float content = s.contentWidth(dial_, function_);
        const float width = screen_.landscape ? std::min(content, sideWidth_) : sideWidth_;
        const float outer = marginX_ + padding_;
        const float left = s.left ? outer : w - outer - width;
        const float bottom = h - marginY_ - padding_;
        const float circlesHeight = std::round(s.circles.height() * dial_);
        const float top = bottom - rowHeight(function_) - std::round(s.raise * dial_) - circlesHeight;
        const float circlesWidth = std::round(s.circles.width() * dial_);
        const float circlesLeft = left + std::floor((width - circlesWidth) / 2);
        const Point center = {circlesLeft - s.circles.left * dial_, top - s.circles.top * dial_};
        const int keys = s.left ? 0 : 100;

        Control dial;
        dial.key = keys;
        dial.rect = inset({center.x - dial_ / 2, center.y - dial_ / 2, center.x + dial_ / 2, center.y + dial_ / 2},
                          padding_);
        dial.nearMisses = true;
        if (s.side->dial == Side::Dial::Cross) {
            dial.kind = Control::Kind::Cross;
            dial.direction = s.side->direction;
            addDirections(dial, false);
        } else {
            dial.slides = true;
            if (s.side->dial == Side::Dial::Buttons) {
                addFaces(dial, s.side->faces, s.side->rotation, s.side->composites);
            } else {
                addSixButtons(dial, s.side->faces, -screen_.settings.rotation * MAX_ROTATION);
            }
            if (definition_.labelsFollowRemaps) relabel(dial);
        }
        layout.controls.push_back(std::move(dial));

        for (size_t i = 0; i < s.side->around.size(); i++) {
            const auto& around = s.side->around[i];
            if (around.type == Around::Type::Space) continue;
            Rect r = placeAround(around, s.rotation, systemScale_, screen_.landscape);
            // Start and Select stay level with the other side's when this dial is let down.
            const float lift = level_ && around.lifted ? std::round(s.drop * dial_) : 0;
            r = inset({center.x + r.left * dial_, center.y + r.top * dial_ - lift, center.x + r.right * dial_,
                       center.y + r.bottom * dial_ - lift},
                      padding_);
            const int key = keys + 1 + static_cast<int>(i);
            Control control;
            if (around.type == Around::Type::Button) {
                control = singleButton(key, r, around.id, around.icon, around.label);
                control.slides = around.slides;
            } else if (around.type == Around::Type::Faces) {
                control.key = key;
                control.rect = r;
                control.slides = true;
                addFaces(control, around.faces, 0, true);
            } else {
                control.key = key;
                control.rect = r;
                control.direction = around.direction;
                if (around.type == Around::Type::Stick) {
                    control.kind = Control::Kind::Stick;
                    control.stickButton = mask(around.id);
                } else {
                    control.kind = Control::Kind::Cross;
                    control.diagonals = around.diagonals;
                    addDirections(control, true);
                }
            }
            control.nearMisses = true;
            layout.controls.push_back(std::move(control));
        }

        const float gap = std::round(function_ * FUNCTION_GAP);
        float x = s.left ? left : left + width - s.rowWidth(function_);
        for (int id : s.functions) {
            const Icon icon = id == FAST_FORWARD ? Icon::FastForward
                              : id == TURBO      ? Icon::Turbo
                              : id == KEYPAD     ? Icon::Keypad
                              : id == L2         ? Icon::Microphone
                              : id == L3         ? Icon::CloseScreen
                                                 : Icon::Menu;
            layout.controls.push_back(singleButton(
                    200 + id, inset({x, bottom - function_, x + function_, bottom}, padding_), id, icon, ""));
            x += function_ + gap;
        }
        return s.left ? Rect{0, top - padding_, left + width + padding_, h}
                      : Rect{left - padding_, top - padding_, w, h};
    }

    /** Names buttons after what the game gets when they're pressed (nothing: no name). */
    void relabel(Control& control) const {
        std::map<uint32_t, std::string> names;
        for (const auto& spot : control.spots) names[spot.buttons] = spot.label;
        for (auto& spot : control.spots) {
            if (spot.composite) continue;
            int id = 0;
            while (id < 15 && mask(id) != spot.buttons) id++;
            const int target = screen_.remaps[id];
            auto name = target < 0 || target > 15 ? names.end() : names.find(mask(target));
            spot.label = name == names.end() ? "" : name->second;
        }
    }

    const Definition& definition_;
    const Screen& screen_;
    Solved left_, right_;
    /** Both sides have a Start, a Select or the like, to keep level. */
    bool level_ = false;
    float padding_ = 0, marginX_ = 0, marginY_ = 0;
    float minDial_ = 0, maxDial_ = 0, minFunction_ = 0, maxFunction_ = 0;
    float spacing_ = 0, systemScale_ = 1, dial_ = 1, function_ = 1, sideWidth_ = 0;
};

/** The number keypad over the middle of the game picture. */
void addKeypad(Layout& layout, const Screen& screen) {
    const float key = std::round(KEYPAD_KEY * screen.density), gap = std::round(KEYPAD_GAP * screen.density);
    const int rows = (static_cast<int>(screen.keypad.size()) + 2) / 3;
    const float width = 3 * key + 2 * gap, height = static_cast<float>(rows) * (key + gap) - gap;
    const float left = std::round(layout.viewport.centerX() - width / 2);
    const float top = std::round(layout.viewport.centerY() - height / 2);
    layout.keypad = Rect{left - gap, top - gap, left + width + gap, top + height + gap};
    for (int i = 0; i < static_cast<int>(screen.keypad.size()) && i < KEYPAD_KEYS; i++) {
        const float x = left + static_cast<float>(i % 3) * (key + gap), y = top + static_cast<float>(i / 3) * (key + gap);
        layout.controls.push_back(singleButton(300 + i, {x, y, x + key, y + key}, KEYPAD_FIRST + i, Icon::None,
                                               screen.keypad[i].c_str()));
    }
}

} // namespace

namespace {

/** Settings from a damaged file can be anything; margins may start past the slider's end (cutouts). */
Settings sane(const Settings& settings) {
    auto within = [](float value, float most, float otherwise) {
        return std::isfinite(value) ? std::clamp(value, 0.0f, most) : otherwise;
    };
    Settings result = settings;
    result.scale = within(settings.scale, 1, DEFAULT_SCALE);
    result.rotation = within(settings.rotation, 1, DEFAULT_ROTATION);
    result.marginX = within(settings.marginX, 2, DEFAULT_MARGIN_X);
    result.marginY = within(settings.marginY, 2, DEFAULT_MARGIN_Y);
    return result;
}

} // namespace

const std::vector<std::string>& controllerNames() {
    static const auto names = [] {
        std::vector<std::string> result;
        for (const auto& [name, definition] : definitions()) result.push_back(name);
        return result;
    }();
    return names;
}

ControllerButtons buttonsOf(const std::string& controller) {
    ControllerButtons result;
    const auto found = definitions().find(controller);
    if (found == definitions().end()) return result;
    const auto& definition = found->second;
    const auto add = [&](int id, std::string label, Icon icon) {
        if (std::ranges::none_of(result.buttons, [&](const auto& known) { return known.id == id; })) {
            result.buttons.push_back({id, std::move(label), icon});
        }
    };
    auto faces = definition.right.faces;
    std::ranges::stable_sort(faces, [](const Face& a, const Face& b) {
        return a.icon != b.icon ? a.icon < b.icon : std::string_view(a.label) < std::string_view(b.label);
    });
    for (const auto& face : faces) add(face.id, face.label, face.icon);
    std::vector<ButtonName> last;
    for (const auto* side : {&definition.left, &definition.right}) {
        for (const auto& around : side->around) {
            if (around.type == Around::Type::Stick || around.type == Around::Type::Cross) {
                (around.direction == Direction::RightStick ? result.rightStick : result.leftStick) = true;
                result.cButtons = result.cButtons || !around.diagonals;
            } else if (around.type == Around::Type::Faces) {
                for (const auto& face : around.faces) add(face.id, face.label, face.icon);
            } else if (around.type == Around::Type::Button) {
                if (around.system) last.push_back({around.id, around.label, around.icon});
                else add(around.id, around.label, around.icon);
            }
        }
    }
    // Only these have sticks that can be pressed.
    if (result.leftStick && result.rightStick && !result.cButtons) {
        add(L3, "L3", Icon::None);
        add(R3, "R3", Icon::None);
    }
    if (definition.touchscreen && !definition.sticks) {
        add(L2, "", Icon::Microphone);
        add(L3, "", Icon::CloseScreen);
    }
    for (auto& button : last) add(button.id, std::move(button.label), button.icon);
    return result;
}

std::string signOf(const std::string& controller, int id) {
    const auto buttons = buttonsOf(controller).buttons;
    const auto button = std::ranges::find(buttons, id, &ButtonName::id);
    if (button == buttons.end()) return {};
    switch (button->icon) {
        case Icon::Cross: return "\u2715";
        case Icon::Circle: return "\u25CB";
        case Icon::Square: return "\u25A1";
        case Icon::Triangle: return "\u25B3";
        default: return button->label;
    }
}

Layout layOut(const std::string& controller, const Screen& screen) {
    Layout layout;
    layout.viewport = {0, screen.topInset, screen.width, screen.height};
    auto definition = definitions().find(controller);
    if (definition == definitions().end()) return layout;
    layout.touchscreen = definition->second.touchscreen;
    if (!screen.controlsVisible || screen.width <= 0 || screen.height <= 0) return layout;
    Screen checked = screen;
    checked.settings = sane(screen.settings);
    layout = Solver(definition->second, checked).solve();
    // Windows too small for the controls leave the game no room: never less than none.
    layout.viewport.right = std::max(layout.viewport.right, layout.viewport.left);
    layout.viewport.bottom = std::max(layout.viewport.bottom, layout.viewport.top);
    if (!screen.keypad.empty()) addKeypad(layout, screen);
    return layout;
}

} // namespace lemuroid::touch
