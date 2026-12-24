// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "keyboards.h"

#include <QCoreApplication>
#include <QCryptographicHash>

#include <algorithm>

#include "keys.h"
#include "platform_sdl.h"
#include "translate.h"

#ifdef _WIN32
#include <windows.h>
// MinGW's doesn't say it's C.
extern "C" {
#include <hidsdi.h>
}
#endif

namespace app {

#ifdef _WIN32

namespace {

constexpr USHORT DESKTOP = 1, KEYBOARD = 6;

QString nameOf(const std::wstring& path) {
    // No access asked: Windows keeps keyboards to itself, but still tells their names.
    const HANDLE device = CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (device == INVALID_HANDLE_VALUE) return {};
    wchar_t name[127] = {};
    const bool told = HidD_GetProductString(device, name, sizeof name - sizeof *name);
    CloseHandle(device);
    return told ? QString::fromWCharArray(name).simplified() : QString();
}

} // namespace

Keyboards::Keyboards(QObject* parent) : QObject(parent) {
    // To the window that has the focus.
    const RAWINPUTDEVICE wanted {DESKTOP, KEYBOARD, 0, nullptr};
    if (RegisterRawInputDevices(&wanted, 1, sizeof wanted)) qApp->installNativeEventFilter(this);
    else logLine("The keyboards can't be told apart");
}

Keyboards::~Keyboards() { qApp->removeNativeEventFilter(this); }

QString Keyboards::idOf(void* device) {
    // Made by a program, not by a keyboard.
    if (device == nullptr) return {};
    if (const auto found = std::ranges::find(devices, device, &std::pair<void*, QString>::first); found != devices.end()) return found->second;
    UINT length = 0;
    GetRawInputDeviceInfoW(device, RIDI_DEVICENAME, nullptr, &length);
    std::wstring path(length, 0);
    if (length == 0 || GetRawInputDeviceInfoW(device, RIDI_DEVICENAME, path.data(), &length) == UINT(-1)) return {};
    path.resize(wcslen(path.c_str()));
    const auto id = QString::fromLatin1(QCryptographicHash::hash(QString::fromStdWString(path).toUtf8(), QCryptographicHash::Sha1).toHex().first(12));
    devices.emplace_back(device, id);
    if (std::ranges::find(known, id, &Keyboard::id) == known.end()) {
        const auto name = nameOf(path);
        known.push_back({id, name.isEmpty() ? tl("Keyboard %1").arg(known.size() + 1) : name});
        logLine("Keyboard " + std::to_string(known.size()) + ": " + known.back().name.toStdString());
    }
    return id;
}

bool Keyboards::nativeEventFilter(const QByteArray& type, void* message, qintptr*) {
    const auto& given = *static_cast<const MSG*>(message);
    // Qt may show each message twice: this is the one for the window.
    if (given.message != WM_INPUT || type != "windows_generic_MSG") return false;
    RAWINPUT input;
    UINT size = sizeof input;
    if (GetRawInputData(HRAWINPUT(given.lParam), RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER)) == UINT(-1) || input.header.dwType != RIM_TYPEKEYBOARD) return false;
    const auto& pressed = input.data.keyboard;
    // 255: a part of another key's code.
    if (pressed.VKey >= 255 || pressed.MakeCode == 0 || pressed.MakeCode > 0x7F) return false;
    const auto place = (pressed.Flags & RI_KEY_E1) != 0 ? SDL_SCANCODE_PAUSE : placeOf(pressed.MakeCode | ((pressed.Flags & RI_KEY_E0) != 0 ? 0x100u : 0u));
    if (place != SDL_SCANCODE_UNKNOWN) emit key(idOf(input.header.hDevice), place, (pressed.Flags & RI_KEY_BREAK) == 0);
    return false;
}

#else

Keyboards::Keyboards(QObject* parent) : QObject(parent) {}
Keyboards::~Keyboards() = default;
QString Keyboards::idOf(void*) { return {}; }
bool Keyboards::nativeEventFilter(const QByteArray&, void*, qintptr*) { return false; }

#endif

} // namespace app
