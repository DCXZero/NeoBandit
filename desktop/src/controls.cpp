// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "controls.h"

#include <QRegularExpression>

#include <algorithm>
#include <cmath>

#include "input.h"
#include "libretro.h"
#include "libretrodroid.h"
#include "platform_sdl.h"
#include "touch/layout.h"
#include "translate.h"

using libretrodroid::Input;
using libretrodroid::LibretroDroid;

namespace app {

std::string styleFromName(const std::string& name) {
    // In the order of STYLES. More than one ("PS3/Xbox 360 pad"): nobody knows.
    static const QRegularExpression KNOWN[] = {
        QRegularExpression("x-?box|xinput|stadia|\\bluna\\b|nvidia|logitech.*\\bf[357]10\\b", QRegularExpression::CaseInsensitiveOption),
        QRegularExpression("play ?station|dual ?shock|dual ?sense|\\bps[1-5]\\b", QRegularExpression::CaseInsensitiveOption),
        QRegularExpression("switch|joy-?con|\\bsnes\\b|super (nintendo|famicom)|\\bs[fn]c?30", QRegularExpression::CaseInsensitiveOption),
    };
    constexpr const char* STYLES[] = {"xbox", "playstation", "switch"};
    const auto text = QString::fromStdString(name);
    std::string style;
    for (size_t i = 0; i < std::size(STYLES); i++) {
        if (!text.contains(KNOWN[i])) continue;
        if (!style.empty()) return "generic";
        style = STYLES[i];
    }
    return style.empty() ? "generic" : style;
}

int addKnownGamepads(const std::string& lines) {
    // SDL's own are better: they also know which gamepads have A and B the other way around.
    std::string unknown;
    for (size_t at = 0; at < lines.size();) {
        const auto end = std::min(lines.find('\n', at), lines.size());
        const auto line = lines.substr(at, end - at);
        at = end + 1;
        if (line.empty() || line.front() == '#') continue;
        char* own = SDL_GetGamepadMappingForGUID(SDL_StringToGUID(line.substr(0, line.find(',')).c_str()));
        if (own == nullptr) unknown += line + '\n';
        SDL_free(own);
    }
    return SDL_AddGamepadMappingsFromIO(SDL_IOFromConstMem(unknown.data(), unknown.size()), true);
}

namespace {

constexpr uint32_t bit(unsigned button) { return 1u << button; }

constexpr float DEAD_ZONE = 0.15f;
constexpr float PRESSED = 0.5f;

constexpr std::array LEFT_STICK = {Action::LeftStickLeft, Action::LeftStickRight, Action::LeftStickUp, Action::LeftStickDown};
constexpr std::array RIGHT_STICK = {Action::RightStickLeft, Action::RightStickRight, Action::RightStickUp, Action::RightStickDown};

float axisAmount(SDL_Gamepad* gamepad, int code) {
    const int index = code - FIRST_AXIS_CODE;
    const auto value = float(SDL_GetGamepadAxis(gamepad, SDL_GamepadAxis(index / 2))) / 32767.0f;
    return std::clamp(index % 2 != 0 ? value : -value, 0.0f, 1.0f);
}

/** The same for every gamepad of a model, by cable or not. */
std::string idOf(SDL_Gamepad* gamepad) {
    const auto maker = SDL_GetGamepadVendor(gamepad), model = SDL_GetGamepadProduct(gamepad);
    if (maker != 0 || model != 0) {
        char text[16];
        SDL_snprintf(text, sizeof text, "%04x-%04x", unsigned(maker), unsigned(model));
        return text;
    }
    std::string id;
    const char* name = SDL_GetGamepadName(gamepad);
    for (const char* c = name != nullptr ? name : "gamepad"; *c != 0; c++) id += SDL_isalnum(*c) ? *c : '_';
    return id;
}

std::string styleOf(SDL_Gamepad* gamepad) {
    switch (SDL_GetGamepadType(gamepad)) {
        case SDL_GAMEPAD_TYPE_XBOX360: case SDL_GAMEPAD_TYPE_XBOXONE: case SDL_GAMEPAD_TYPE_STEAM: return "xbox";
        case SDL_GAMEPAD_TYPE_PS3: case SDL_GAMEPAD_TYPE_PS4: case SDL_GAMEPAD_TYPE_PS5: return "playstation";
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return "switch";
        case SDL_GAMEPAD_TYPE_GAMECUBE: return "generic";
        default: break;
    }
    // SDL says A when it doesn't know, too.
    switch (SDL_GetGamepadButtonLabel(gamepad, SDL_GAMEPAD_BUTTON_SOUTH)) {
        case SDL_GAMEPAD_BUTTON_LABEL_B: return "switch";
        case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "playstation";
        default: break;
    }
    const char* name = SDL_GetGamepadName(gamepad);
    return styleFromName(name != nullptr ? name : "");
}

/** SDL's keys are libretro's for the characters; the others need this. */
unsigned retroKey(SDL_Keycode key) {
    if (key < 128) return unsigned(key);
    if (key >= SDLK_F1 && key <= SDLK_F12) return RETROK_F1 + unsigned(key - SDLK_F1);
    if (key >= SDLK_KP_1 && key <= SDLK_KP_9) return RETROK_KP1 + unsigned(key - SDLK_KP_1);
    switch (key) {
        case SDLK_KP_0: return RETROK_KP0;
        case SDLK_KP_PERIOD: return RETROK_KP_PERIOD;
        case SDLK_KP_DIVIDE: return RETROK_KP_DIVIDE;
        case SDLK_KP_MULTIPLY: return RETROK_KP_MULTIPLY;
        case SDLK_KP_MINUS: return RETROK_KP_MINUS;
        case SDLK_KP_PLUS: return RETROK_KP_PLUS;
        case SDLK_KP_ENTER: return RETROK_KP_ENTER;
        case SDLK_UP: return RETROK_UP;
        case SDLK_DOWN: return RETROK_DOWN;
        case SDLK_LEFT: return RETROK_LEFT;
        case SDLK_RIGHT: return RETROK_RIGHT;
        case SDLK_INSERT: return RETROK_INSERT;
        case SDLK_HOME: return RETROK_HOME;
        case SDLK_END: return RETROK_END;
        case SDLK_PAGEUP: return RETROK_PAGEUP;
        case SDLK_PAGEDOWN: return RETROK_PAGEDOWN;
        case SDLK_NUMLOCKCLEAR: return RETROK_NUMLOCK;
        case SDLK_CAPSLOCK: return RETROK_CAPSLOCK;
        case SDLK_SCROLLLOCK: return RETROK_SCROLLOCK;
        case SDLK_LSHIFT: return RETROK_LSHIFT;
        case SDLK_RSHIFT: return RETROK_RSHIFT;
        case SDLK_LCTRL: return RETROK_LCTRL;
        case SDLK_RCTRL: return RETROK_RCTRL;
        case SDLK_LALT: return RETROK_LALT;
        case SDLK_RALT: return RETROK_RALT;
        case SDLK_PRINTSCREEN: return RETROK_PRINT;
        case SDLK_PAUSE: return RETROK_PAUSE;
        default: return RETROK_UNKNOWN;
    }
}

} // namespace

Controls::~Controls() {
    for (auto& pad : pads) if (pad.gamepad != nullptr) SDL_CloseGamepad(pad.gamepad);
}

void Controls::setGame(const lemuroid::catalog::GameSystem* system, const lemuroid::catalog::SystemCoreConfig* config,
                       lemuroid::input::Remaps gameRemaps, const std::string& turboButtons) {
    releaseAll();
    lookAtAxes();
    remaps = std::move(gameRemaps);
    turbo = {};
    turbo.restore(lemuroid::input::Turbo::decode(turboButtons));
    message = {};
    // Those that were already there take a moment to be found.
    settled = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    sent = {};
    controllers = {};
    if (config != nullptr) {
        for (const auto& port : config->controllers) {
            if (port.port >= 0 && port.port < PLAYERS && !port.configs.empty()) controllers[size_t(port.port)] = &port.configs.front();
        }
    }
    keyboardGame = system != nullptr && system->id == "DOS";
    keySet = system != nullptr ? keySetOf(system->id) : KeySet::Common;
    mame = keySet == KeySet::Mame;
}

void Controls::setControllers(const std::map<int, const lemuroid::catalog::ControllerConfig*>& types) {
    for (const auto& [port, type] : types) if (port >= 0 && port < PLAYERS) controllers[size_t(port)] = type;
    // MAME's follow the kind of controller.
    if (mame && controllers[0] != nullptr) keySet = controllers[0]->touchControllerId == "ARCADE_6" ? KeySet::ArcadeSix : KeySet::Mame;
}

void Controls::setConfig(ControlsConfig given) {
    releaseAll();
    config = std::move(given);
    givePlayers();
}

std::string Controls::styleOf(SDL_JoystickID id) const {
    if (!config.icons.empty()) return config.icons;
    auto* gamepad = SDL_GetGamepadFromID(id);
    return gamepad != nullptr ? app::styleOf(gamepad) : Gamepad().style;
}

std::vector<Controls::Gamepad> Controls::gamepads() const {
    std::vector<Gamepad> list;
    for (const auto& pad : pads) {
        if (pad.gamepad == nullptr) continue;
        const char* name = SDL_GetGamepadName(pad.gamepad);
        list.push_back({pad.player, pad.id, name != nullptr ? name : tls("Gamepad"), styleOf(SDL_GetGamepadID(pad.gamepad)), pad.key, pad.number});
    }
    return list;
}

Controls::GamepadState Controls::stateOf(const std::string& id) const {
    GamepadState state;
    for (const auto& pad : pads) {
        if (pad.gamepad == nullptr || pad.id != id) continue;
        for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++) if (SDL_GetGamepadButton(pad.gamepad, SDL_GamepadButton(i))) state.buttons |= bit(unsigned(i));
        for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; i++) {
            const auto value = std::max(-1.0f, float(SDL_GetGamepadAxis(pad.gamepad, SDL_GamepadAxis(i))) / 32767.0f);
            if (std::abs(value) > std::abs(state.axes[size_t(i)])) state.axes[size_t(i)] = value;
        }
    }
    return state;
}

Controls::Pad* Controls::padOf(SDL_JoystickID id) {
    for (auto& pad : pads) if (pad.gamepad != nullptr && SDL_GetGamepadID(pad.gamepad) == id) return &pad;
    return nullptr;
}

const Bindings& Controls::bindingsOf(const Pad& pad) const {
    const auto own = config.gamepads.find(pad.id);
    return own != config.gamepads.end() ? own->second : defaultButtons();
}

float Controls::amount(const Pad& pad, Action action) const {
    float most = 0;
    for (const int code : bindingsOf(pad).of(action)) {
        if (code >= FIRST_AXIS_CODE) most = std::max(most, axisAmount(pad.gamepad, code));
        else if (code < 64 && (pad.held >> code & 1) != 0) most = 1;
    }
    return most;
}

float Controls::amountOfKeys(int player, Action action) const {
    const auto pressed = [&](const Keys& keys) {
        return std::ranges::any_of(config.keyboard.of(action), [&](int code) {
            return size_t(code) < keys.held.size() && (keys.held[size_t(code)] || keys.tapped[size_t(code)]);
        });
    };
    return (player == config.keyboardPlayer && pressed(keyboards[0])) || pressed(keyboards[keyboardOf(player)]) ? 1 : 0;
}

void Controls::givePlayers() {
    std::array<bool, PLAYERS> taken {};
    std::vector<Pad*> others;
    for (auto& pad : pads) {
        if (pad.gamepad == nullptr) continue;
        const auto chosen = config.players.find(pad.key);
        if (chosen == config.players.end()) {
            others.push_back(&pad);
            continue;
        }
        pad.player = std::clamp(chosen->second, NOBODY, PLAYERS - 1);
        if (pad.player != NOBODY) taken[size_t(pad.player)] = true;
    }
    // Those that already play stay where they are.
    for (const bool playing : {true, false}) {
        for (auto*& pad : others) {
            if (pad == nullptr || (playing && (pad->player == NOBODY || taken[size_t(pad->player)]))) continue;
            if (!playing) {
                const auto free = std::ranges::find(taken, false);
                pad->player = free == taken.end() ? NOBODY : int(free - taken.begin());
            }
            if (pad->player != NOBODY) taken[size_t(pad->player)] = true;
            pad = nullptr;
        }
    }
}

std::string Controls::used(const SDL_Event& event) {
    const auto* pad = event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ? padOf(event.gbutton.which) : nullptr;
    return pad != nullptr ? pad->key : std::string();
}

uint32_t Controls::remapped(int player, uint32_t buttons) const {
    const auto own = remaps.find(player);
    if (own == remaps.end()) return buttons;
    uint32_t result = 0;
    for (int button = 0; button < RETROPAD_BUTTONS; button++) {
        if ((buttons & bit(unsigned(button))) == 0) continue;
        const auto other = own->second.find(button);
        const int target = other != own->second.end() ? other->second : button;
        if (target != lemuroid::input::NO_BUTTON) result |= bit(unsigned(target));
    }
    return result;
}

uint32_t Controls::withTurbo(int player, uint32_t buttons) {
    using Does = lemuroid::input::Turbo::Action;
    auto& own = repeats[size_t(player)];
    const auto now = std::chrono::steady_clock::now();
    for (int button = 0; button < RETROPAD_BUTTONS; button++) {
        const auto mask = bit(unsigned(button));
        if (((buttons ^ own.held) & mask) == 0) continue;
        const bool pressed = (buttons & mask) != 0;
        const auto does = turbo.onButton(player, button, pressed);
        own.plain &= ~mask;
        own.repeating &= ~mask;
        if (does == Does::StartRepeat) {
            own.repeating |= mask;
            own.since[size_t(button)] = now;
        } else if (does == Does::Pass && pressed) {
            own.plain |= mask;
        } else if (does == Does::Consumed && pressed) {
            message = {"turbo", tl(turbo.buttons(player).contains(button) ? "Turbo on: %1" : "Turbo off: %1").arg(signOf(player, button)).toStdString()};
        }
    }
    own.held = buttons;
    uint32_t result = own.plain;
    for (int button = 0; own.repeating != 0 && button < RETROPAD_BUTTONS; button++) {
        if ((own.repeating & bit(unsigned(button))) == 0) continue;
        const auto time = std::chrono::duration_cast<std::chrono::milliseconds>(now - own.since[size_t(button)]).count();
        if (time % (lemuroid::input::TURBO_PRESS_MS + lemuroid::input::TURBO_RELEASE_MS) < lemuroid::input::TURBO_PRESS_MS) result |= bit(unsigned(button));
    }
    return result;
}

QString Controls::signOf(int player, int button) const {
    const auto key = keyedAs(Action(button), keySet);
    if (isArcade(key)) return arcadeName(key);
    const auto* controller = controllers[size_t(player)];
    const auto sign = controller != nullptr ? withSymbols(QString::fromStdString(lemuroid::touch::signOf(controller->touchControllerId, button))) : QString();
    return sign.isEmpty() ? actionName(Action(button)) : sign;
}

std::string Controls::turboSign() const {
    QStringList lines;
    bool others = false;
    for (int player = 0; player < PLAYERS; player++) {
        const auto on = turbo.buttons(player);
        if (on.empty()) continue;
        QStringList signs;
        for (const auto action : {Action::A, Action::B, Action::X, Action::Y, Action::L, Action::R, Action::L2, Action::R2}) {
            if (on.contains(int(action))) signs << signOf(player, int(action));
        }
        // An arcade machine's letters are in other places.
        if (isArcade(keyedAs(Action::A, keySet))) signs.sort();
        others = others || player > 0;
        lines << QString("P%1:  %2").arg(player + 1).arg(signs.join("  "));
    }
    // Alone, there's nobody to tell from.
    return (others ? lines.join('\n') : lines.join(QString()).mid(5)).toStdString();
}

std::optional<std::string> Controls::turboChanged() {
    return turbo.takeChanged() ? std::optional(turbo.encode()) : std::nullopt;
}

std::optional<std::pair<int, bool>> Controls::crossed(Pad& pad, const SDL_GamepadAxisEvent& event) {
    for (const bool positive : {false, true}) {
        const int code = axisCode(event.axis, positive);
        const auto mask = bit(unsigned(code - FIRST_AXIS_CODE));
        const float value = std::clamp(float(positive ? event.value : -event.value) / 32767.0f, 0.0f, 1.0f);
        const bool was = (pad.axes & mask) != 0;
        // Held around half way, it doesn't press itself again and again.
        const bool is = value > (was ? PRESSED - 0.1f : PRESSED + 0.1f);
        if (was == is) continue;
        pad.axes ^= mask;
        return std::pair(code, is);
    }
    return std::nullopt;
}

std::optional<std::pair<Action, bool>> Controls::shortcut(const SDL_Event& event) {
    std::optional<std::pair<int, bool>> change;
    Pad* pad = nullptr;
    if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || event.type == SDL_EVENT_GAMEPAD_BUTTON_UP) {
        pad = padOf(event.gbutton.which);
        change = std::pair(int(event.gbutton.button), event.gbutton.down);
    } else if (event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && (pad = padOf(event.gaxis.which)) != nullptr) {
        change = crossed(*pad, event.gaxis);
    }
    if (pad == nullptr || !change || pad->player == NOBODY) return std::nullopt;
    const auto* action = bindingsOf(*pad).find(change->first);
    // Turbo is held together with the game's buttons.
    if (action == nullptr || !isShortcut(*action) || *action == Action::Turbo) return std::nullopt;
    return std::pair(*action, change->second);
}

void Controls::lookAtAxes() {
    for (auto& pad : pads) {
        pad.axes = 0;
        if (pad.gamepad == nullptr) continue;
        for (int code = FIRST_AXIS_CODE; code < axisCode(SDL_GAMEPAD_AXIS_COUNT, false); code++) {
            if (axisAmount(pad.gamepad, code) > PRESSED + 0.1f) pad.axes |= bit(unsigned(code - FIRST_AXIS_CODE));
        }
    }
}

void Controls::listen(const std::string& id) {
    listened = id;
    lookAtAxes();
}

std::optional<int> Controls::pressed(const SDL_Event& event) {
    if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        const auto* pad = padOf(event.gbutton.which);
        if (pad != nullptr && pad->id == listened) return int(event.gbutton.button);
    } else if (event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION) {
        auto* pad = padOf(event.gaxis.which);
        if (pad == nullptr) return std::nullopt;
        const auto change = crossed(*pad, event.gaxis);
        if (change && change->second && pad->id == listened) return change->first;
    }
    return std::nullopt;
}

void Controls::addGamepad(SDL_JoystickID id) {
    const auto place = std::ranges::find(pads, nullptr, &Pad::gamepad);
    if (place == pads.end() || padOf(id) != nullptr) return;
    Pad pad;
    pad.gamepad = SDL_OpenGamepad(id);
    if (pad.gamepad == nullptr) return;
    pad.id = idOf(pad.gamepad);
    const auto isKnown = [&](const auto& other) { return other.gamepad != nullptr && other.id == pad.id && other.number == pad.number; };
    while (std::ranges::any_of(pads, isKnown)) pad.number++;
    // Some tell one from another of their kind; the rest go by the order they came in.
    std::string serial;
    const char* told = SDL_GetGamepadSerial(pad.gamepad);
    for (const char* c = told != nullptr ? told : ""; *c != 0; c++) if (SDL_isalnum(*c)) serial += *c;
    pad.key = pad.id + '-' + (serial.empty() ? std::to_string(pad.number) : serial);
    *place = pad;
    givePlayers();
    const char* name = SDL_GetGamepadName(pad.gamepad);
    logLine((place->player == NOBODY ? "No player" : "Player " + std::to_string(place->player + 1)) + ": " + (name != nullptr ? name : "gamepad"));
    tellGamepad(*place, true);
}

void Controls::tellGamepad(const Pad& pad, bool came) {
    if (std::chrono::steady_clock::now() < settled) return;
    const char* name = SDL_GetGamepadName(pad.gamepad);
    const auto whose = pad.player == NOBODY ? QString() : '\n' + tl("Player %1").arg(pad.player + 1);
    message = {"controls", (tl(came ? "%1 connected" : "%1 disconnected").arg(name != nullptr ? QString::fromUtf8(name) : tl("Gamepad")) + whose).toStdString()};
}

void Controls::onKey(const SDL_KeyboardEvent& key) {
    if (keyboardGame) {
        if (key.repeat) return;
        const auto held = std::find_if(gameKeys.begin(), gameKeys.end(), [&](const auto& one) { return one.first == key.scancode; });
        if (key.down == (held != gameKeys.end())) return;
        const unsigned code = retroKey(key.down ? key.key : held->second);
        if (code == RETROK_UNKNOWN) return;
        if (key.down) gameKeys.emplace_back(key.scancode, key.key);
        else gameKeys.erase(held);
        LibretroDroid::getInstance().onKeyboardEvent(key.down, code, code < 128 ? code : 0);
        return;
    }
    if (key.scancode <= SDL_SCANCODE_UNKNOWN || key.scancode >= SDL_SCANCODE_COUNT) return;
    auto& keys = keyboards[key.which < keyboards.size() ? key.which : 0];
    keys.held[size_t(key.scancode)] = key.down;
    if (key.down) keys.tapped.set(size_t(key.scancode));
}

void Controls::onMouse(float x, float y, bool pressed) {
    if (!pressed) return releaseTouch();
    touching = true;
    LibretroDroid::getInstance().onTouchEvent(x * 2 - 1, y * 2 - 1);
}

void Controls::releaseTouch() {
    if (!touching) return;
    touching = false;
    LibretroDroid::getInstance().onTouchEvent(-10, -10);
}

void Controls::handle(const SDL_Event& event) {
    switch (event.type) {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            onKey(event.key);
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event.button.button == SDL_BUTTON_LEFT) onMouse(event.button.x, event.button.y, event.button.down);
            break;
        case SDL_EVENT_MOUSE_MOTION:
            if (touching) onMouse(event.motion.x, event.motion.y, (event.motion.state & SDL_BUTTON_LMASK) != 0);
            break;
        case SDL_EVENT_GAMEPAD_ADDED:
            addGamepad(event.gdevice.which);
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            for (auto& pad : pads) {
                if (pad.gamepad == nullptr || SDL_GetGamepadID(pad.gamepad) != event.gdevice.which) continue;
                tellGamepad(pad, false);
                SDL_CloseGamepad(pad.gamepad);
                pad = {};
            }
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
            if (auto* const from = padOf(event.gbutton.which); from != nullptr && from->player != NOBODY && event.gbutton.button < 64) {
                auto& pad = *from;
                const auto mask = uint64_t(1) << event.gbutton.button;
                pad.held = event.gbutton.down ? pad.held | mask : pad.held & ~mask;
                const auto* action = bindingsOf(pad).find(event.gbutton.button);
                if (event.gbutton.down && action != nullptr && int(*action) < RETROPAD_BUTTONS) tapped[size_t(pad.player)] |= bit(unsigned(*action));
            }
            break;
        default:
            break;
    }
}

bool Controls::hasGamepad() const {
    return std::ranges::any_of(pads, [](const auto& pad) { return pad.gamepad != nullptr && pad.player != NOBODY; });
}

bool Controls::plays(const SDL_Event& event) {
    if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        const auto* pad = padOf(event.gbutton.which);
        return pad != nullptr && pad->player != NOBODY;
    }
    return event.type == SDL_EVENT_KEY_DOWN && (keyboardGame || config.keyboard.find(event.key.scancode) != nullptr);
}

uint32_t Controls::turboButtons(bool held) const {
    if (held && touched.turbo) return 0xFFFF;
    // As they are before the game's remaps.
    uint32_t result = 0;
    const auto on = turbo.buttons(0);
    for (int button = 0; !on.empty() && button < RETROPAD_BUTTONS; button++) {
        for (const int each : on) if ((remapped(0, bit(unsigned(button))) & bit(unsigned(each))) != 0) result |= bit(unsigned(button));
    }
    return result;
}

void Controls::touchButton(int button, bool pressed) {
    const auto mask = bit(unsigned(button));
    touched.held = pressed ? touched.held | mask : touched.held & ~mask;
    if (pressed) touched.tapped |= mask;
}

void Controls::keypadButton(int button, bool pressed) {
    const auto mask = bit(unsigned(button));
    touched.keypad = pressed ? touched.keypad | mask : touched.keypad & ~mask;
    if (pressed) touched.keypadTapped |= mask;
}

void Controls::sendMotion(int player, unsigned source, Stick value, Stick& last) {
    if (value.x == last.x && value.y == last.y) return;
    last = value;
    LibretroDroid::getInstance().onMotionEvent(unsigned(player), source, value.x, value.y);
}

void Controls::send() {
    auto& engine = LibretroDroid::getInstance();
    for (int player = 0; player < PLAYERS; player++) {
        const auto index = size_t(player);
        uint32_t buttons = tapped[index];
        tapped[index] = 0;
        Stick left, right;
        auto stick = [](const auto& amountOf, const std::array<Action, 4>& cross) {
            const Stick value { amountOf(cross[1]) - amountOf(cross[0]), amountOf(cross[3]) - amountOf(cross[2]) };
            return std::hypot(value.x, value.y) < DEAD_ZONE ? Stick {} : value;
        };
        const auto ofKeys = [&](Action action) { return amountOfKeys(player, action); };
        bool turboHeld = ofKeys(Action::Turbo) > 0;
        // The last one that is moved.
        const auto take = [&](const auto& amountOf) {
            if (const auto now = stick(amountOf, LEFT_STICK); now.x != 0 || now.y != 0) left = now;
            if (const auto now = stick(amountOf, RIGHT_STICK); now.x != 0 || now.y != 0) right = now;
        };
        for (const auto& pad : pads) {
            if (pad.gamepad == nullptr || pad.player != player) continue;
            const auto ofPad = [&](Action action) { return amount(pad, action); };
            for (int button = 0; button < RETROPAD_BUTTONS; button++) if (ofPad(Action(button)) > PRESSED) buttons |= bit(unsigned(button));
            take(ofPad);
            turboHeld |= ofPad(Action::Turbo) > PRESSED;
        }
        uint32_t byName = 0;
        for (int button = 0; button < RETROPAD_BUTTONS; button++) {
            const auto key = keyedAs(Action(button), keySet);
            if (!hasKeys(Action(button), keySet) || ofKeys(key) <= 0) continue;
            // An arcade machine's A is always A: the game's remaps are for the places on a gamepad.
            (isArcade(key) ? byName : buttons) |= bit(unsigned(button));
        }
        take(ofKeys);
        if (player == 0) {
            buttons |= touched.held | std::exchange(touched.tapped, 0);
            turboHeld |= touched.turbo;
        }
        turbo.setTurboHeld(player, turboHeld);
        buttons = withTurbo(player, remapped(player, buttons) | byName);

        // As on Android: on controllers with a single cross or stick, either of the gamepad's or the keyboard's moves it.
        Stick dpad;
        if (const auto* controller = controllers[index]; controller != nullptr && controller->mergeDPADAndLeftStickEvents) {
            if (left.x == 0 && left.y == 0) {
                auto on = [&](unsigned button) { return (buttons & bit(button)) != 0 ? 1.0f : 0.0f; };
                left = { on(RETRO_DEVICE_ID_JOYPAD_RIGHT) - on(RETRO_DEVICE_ID_JOYPAD_LEFT),
                         on(RETRO_DEVICE_ID_JOYPAD_DOWN) - on(RETRO_DEVICE_ID_JOYPAD_UP) };
            } else {
                dpad = left;
            }
            if (controller->mergeIntoDPADOnly) left = {};
        }
        if (player == 0) {
            buttons |= touched.keypad | std::exchange(touched.keypadTapped, 0);
            if (touched.left.x != 0 || touched.left.y != 0) left = touched.left;
            if (touched.right.x != 0 || touched.right.y != 0) right = touched.right;
        }

        auto& last = sent[index];
        sendMotion(player, Input::MOTION_SOURCE_DPAD, dpad, last.dpad);
        sendMotion(player, Input::MOTION_SOURCE_ANALOG_LEFT, left, last.left);
        sendMotion(player, Input::MOTION_SOURCE_ANALOG_RIGHT, right, last.right);
        for (uint32_t changed = buttons ^ last.buttons; changed != 0; changed &= changed - 1) {
            const auto button = unsigned(SDL_MostSignificantBitIndex32(changed & (~changed + 1)));
            engine.onButton(unsigned(player), int(button), (buttons & bit(button)) != 0);
        }
        last.buttons = buttons;
    }
    for (auto& keys : keyboards) keys.tapped.reset();
}

void Controls::releaseKeys() {
    keyboards = {};
    auto& engine = LibretroDroid::getInstance();
    for (const auto& [place, key] : gameKeys) engine.onKeyboardEvent(false, retroKey(key), 0);
    gameKeys.clear();
    releaseTouch();
}

void Controls::releaseAll() {
    releaseKeys();
    tapped = {};
    touched = {};
    for (auto& pad : pads) {
        pad.held = 0;
        if (pad.gamepad != nullptr) SDL_RumbleGamepad(pad.gamepad, 0, 0, 0);
    }
    turbo.releaseAll();
    repeats = {};
    // The engine's side is cleared by its pause: start from nothing there too.
    sent = {};
}

void Controls::rumble(int player, float weak, float strong) {
    auto level = [](float value) { return Uint16(std::clamp(value, 0.0f, 1.0f) * 65535.0f); };
    // Until the game says otherwise; the time limit is for a game that never does.
    for (auto& pad : pads) if (pad.gamepad != nullptr && pad.player == player) SDL_RumbleGamepad(pad.gamepad, level(strong), level(weak), 5000);
}

} // namespace app
