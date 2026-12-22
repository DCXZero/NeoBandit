// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "keys.h"

#include <QKeyEvent>

#include <algorithm>
#include <array>
#include <utility>

#ifdef _WIN32
#include <windows.h>
#endif

namespace app {

namespace {

/** By PC scan code. Windows and Linux agree on these 88. */
constexpr std::array<SDL_Scancode, 89> PLACES = {
    SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5, SDL_SCANCODE_6,
    SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9, SDL_SCANCODE_0, SDL_SCANCODE_MINUS, SDL_SCANCODE_EQUALS, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_TAB,
    SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_T, SDL_SCANCODE_Y, SDL_SCANCODE_U, SDL_SCANCODE_I,
    SDL_SCANCODE_O, SDL_SCANCODE_P, SDL_SCANCODE_LEFTBRACKET, SDL_SCANCODE_RIGHTBRACKET, SDL_SCANCODE_RETURN, SDL_SCANCODE_LCTRL, SDL_SCANCODE_A, SDL_SCANCODE_S,
    SDL_SCANCODE_D, SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_L, SDL_SCANCODE_SEMICOLON,
    SDL_SCANCODE_APOSTROPHE, SDL_SCANCODE_GRAVE, SDL_SCANCODE_LSHIFT, SDL_SCANCODE_BACKSLASH, SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_V,
    SDL_SCANCODE_B, SDL_SCANCODE_N, SDL_SCANCODE_M, SDL_SCANCODE_COMMA, SDL_SCANCODE_PERIOD, SDL_SCANCODE_SLASH, SDL_SCANCODE_RSHIFT, SDL_SCANCODE_KP_MULTIPLY,
    SDL_SCANCODE_LALT, SDL_SCANCODE_SPACE, SDL_SCANCODE_CAPSLOCK, SDL_SCANCODE_F1, SDL_SCANCODE_F2, SDL_SCANCODE_F3, SDL_SCANCODE_F4, SDL_SCANCODE_F5,
    SDL_SCANCODE_F6, SDL_SCANCODE_F7, SDL_SCANCODE_F8, SDL_SCANCODE_F9, SDL_SCANCODE_F10, SDL_SCANCODE_NUMLOCKCLEAR, SDL_SCANCODE_SCROLLLOCK, SDL_SCANCODE_KP_7,
    SDL_SCANCODE_KP_8, SDL_SCANCODE_KP_9, SDL_SCANCODE_KP_MINUS, SDL_SCANCODE_KP_4, SDL_SCANCODE_KP_5, SDL_SCANCODE_KP_6, SDL_SCANCODE_KP_PLUS, SDL_SCANCODE_KP_1,
    SDL_SCANCODE_KP_2, SDL_SCANCODE_KP_3, SDL_SCANCODE_KP_0, SDL_SCANCODE_KP_PERIOD, SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_NONUSBACKSLASH, SDL_SCANCODE_F11,
    SDL_SCANCODE_F12,
};

/** The others have a number of their own on each system. Windows': 0x100 and the code after 0xE0. */
constexpr std::pair<quint32, SDL_Scancode> OTHERS[] = {
#ifdef _WIN32
    {0x11C, SDL_SCANCODE_KP_ENTER}, {0x11D, SDL_SCANCODE_RCTRL}, {0x135, SDL_SCANCODE_KP_DIVIDE}, {0x137, SDL_SCANCODE_PRINTSCREEN},
    {0x138, SDL_SCANCODE_RALT}, {0x145, SDL_SCANCODE_NUMLOCKCLEAR}, {0x147, SDL_SCANCODE_HOME}, {0x148, SDL_SCANCODE_UP},
    {0x149, SDL_SCANCODE_PAGEUP}, {0x14B, SDL_SCANCODE_LEFT}, {0x14D, SDL_SCANCODE_RIGHT}, {0x14F, SDL_SCANCODE_END},
    {0x136, SDL_SCANCODE_RSHIFT}, {0x150, SDL_SCANCODE_DOWN}, {0x151, SDL_SCANCODE_PAGEDOWN}, {0x152, SDL_SCANCODE_INSERT}, {0x153, SDL_SCANCODE_DELETE},
#else
    {96, SDL_SCANCODE_KP_ENTER}, {97, SDL_SCANCODE_RCTRL}, {98, SDL_SCANCODE_KP_DIVIDE}, {99, SDL_SCANCODE_PRINTSCREEN},
    {100, SDL_SCANCODE_RALT}, {102, SDL_SCANCODE_HOME}, {103, SDL_SCANCODE_UP}, {104, SDL_SCANCODE_PAGEUP},
    {105, SDL_SCANCODE_LEFT}, {106, SDL_SCANCODE_RIGHT}, {107, SDL_SCANCODE_END}, {108, SDL_SCANCODE_DOWN},
    {109, SDL_SCANCODE_PAGEDOWN}, {110, SDL_SCANCODE_INSERT}, {111, SDL_SCANCODE_DELETE}, {119, SDL_SCANCODE_PAUSE},
#endif
};

SDL_Scancode placeOf(quint32 native) {
#ifdef _WIN32
    // Qt gives both bytes (0xE048), or only a mark (0x148).
    if (native > 0xFF) native = 0x100 | (native & 0xFF);
#else
    // X11 and Wayland count from 8.
    native = native >= 8 ? native - 8 : 0;
#endif
    if (native < PLACES.size()) return PLACES[native];
    for (const auto& [code, place] : OTHERS) if (code == native) return place;
    return SDL_SCANCODE_UNKNOWN;
}

} // namespace

SDL_Event toSdl(const QKeyEvent& event, bool down) {
    SDL_Event result {};
    result.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    result.key.down = down;
    result.key.repeat = event.isAutoRepeat();
    result.key.scancode = placeOf(event.nativeScanCode());
    // On Windows it has Num Lock's code.
    if (event.key() == Qt::Key_Pause) result.key.scancode = SDL_SCANCODE_PAUSE;
    result.key.key = SDL_GetKeyFromScancode(result.key.scancode, SDL_KMOD_NONE, false);
    // The user's layout for letters. The rest go by place: games look for the key, not for what it
    // writes with Shift ("!" isn't a key, 1 is).
    if (const int key = event.key(); key >= 'A' && key <= 'Z') result.key.key = SDL_Keycode(key + ('a' - 'A'));
    return result;
}

std::string writtenOn([[maybe_unused]] SDL_Scancode place) {
#ifdef _WIN32
    // Not the numeric keypad's: their digits would look like the others.
    const auto found = std::find(PLACES.begin(), PLACES.end(), place);
    if (found == PLACES.end() || place == SDL_SCANCODE_UNKNOWN || (place >= SDL_SCANCODE_KP_DIVIDE && place <= SDL_SCANCODE_KP_PERIOD)) return {};
    const UINT key = MapVirtualKeyW(UINT(found - PLACES.begin()), MAPVK_VSC_TO_VK);
    // The high bit marks accents waiting for their letter.
    const auto letter = char16_t(MapVirtualKeyW(key, MAPVK_VK_TO_CHAR) & 0x7FFF);
    if (letter > u' ') return QString(QChar(letter)).toUpper().toStdString();
#endif
    return {};
}

} // namespace app
