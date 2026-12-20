// SPDX-License-Identifier: GPL-3.0-or-later

#include "controllers.h"

#include <algorithm>
#include <cctype>
#include <set>

namespace lemuroid::input {

namespace {

constexpr const char* SIX_BUTTONS = "default_6";
constexpr const char* PORTRAIT = "portrait";

constexpr int IO_SUPPORT_OFFSET = 0x190;
constexpr int IO_SUPPORT_LENGTH = 16;
constexpr int SMD_HEADER = 512;
constexpr int SMD_BLOCK = 16384;

bool textAt(const std::vector<uint8_t>& head, size_t at, const std::string& value) {
    return head.size() >= at + value.size() && std::equal(value.begin(), value.end(), head.begin() + static_cast<long>(at));
}

bool endsWithIgnoreCase(const std::string& text, const std::string& suffix) {
    if (text.size() < suffix.size()) return false;
    return std::equal(suffix.begin(), suffix.end(), text.end() - static_cast<long>(suffix.size()), [](char a, char b) {
        return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
    });
}

/** .smd ROMs are interleaved in 16 KB blocks: odd bytes in the first half, even ones in the second. */
std::optional<std::string> smdIoSupport(const std::vector<uint8_t>& head) {
    if (head.size() < static_cast<size_t>(SEGA_HEAD_BYTES)) return std::nullopt;
    std::string bytes;
    for (int i = 0; i < IO_SUPPORT_LENGTH; i++) {
        int offset = IO_SUPPORT_OFFSET + i;
        int half = SMD_BLOCK / 2;
        int index = offset % 2 == 0 ? half + offset / 2 : offset / 2;
        bytes.push_back(static_cast<char>(head[SMD_HEADER + index]));
    }
    return bytes;
}

/** A title without regions, tags, punctuation or case. */
std::string normalize(const std::string& title) {
    std::string withoutTags;
    for (size_t i = 0; i < title.size(); i++) {
        char open = title[i];
        if (open == '(' || open == '[') {
            char close = open == '(' ? ')' : ']';
            size_t end = title.find_first_of(std::string(1, close) + "\n\r", i + 1);
            if (end != std::string::npos && title[end] == close) {
                i = end;
                continue;
            }
        }
        withoutTags.push_back(open);
    }
    std::string result;
    for (char c : withoutTags) {
        auto lower = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if ((lower >= 'a' && lower <= 'z') || (lower >= '0' && lower <= '9')) result.push_back(lower);
    }
    return result;
}

/** 6-button games whose header doesn't list the 6-button pad (from OpenEmu's Genesis Plus GX core). */
const std::set<std::string>& sixButtonTitles() {
    static const std::set<std::string> titles = [] {
        std::set<std::string> set;
        for (const char* title : {
                     "Batman Forever",
                     "Boogerman - A Pick and Flick Adventure",
                     "Coach K College Basketball",
                     "Comix Zone",
                     "Davis Cup Tennis ~ Davis Cup World Tour",
                     "Davis Cup World Tour",
                     "Davis Cup II",
                     "Dragon Ball Z - Buyuu Retsuden",
                     "Dragon Ball Z - L'Appel du Destin",
                     "Duke Nukem 3D",
                     "Greatest Heavyweights",
                     "Lost Vikings, The",
                     "Marsupilami",
                     "Mortal Kombat",
                     "Nightmare Circus",
                     "Shaq-Fu",
                     "Shinobi III - Return of the Ninja Master",
                     "Super Shinobi II, The",
                     "Skeleton Krew",
                     "Street Racer",
                     "TechnoClash",
                     "Urban Strike",
                     "WWF Royal Rumble",
             }) {
            set.insert(normalize(title));
        }
        return set;
    }();
    return titles;
}

bool hasName(const std::vector<catalog::ControllerConfig>& controllers, const char* name) {
    return std::any_of(controllers.begin(), controllers.end(), [&](const auto& it) { return it.name == name; });
}

} // namespace

std::string controllerPreferenceKey(const std::string& systemDbName, const std::string& coreName, int port) {
    return "pref_key_controller_type_" + systemDbName + "_" + coreName + "_" + std::to_string(port);
}

bool supportsAutomatic(int port, const std::vector<catalog::ControllerConfig>& controllers) {
    return port == 0 && controllers.size() == 2 && (hasName(controllers, SIX_BUTTONS) || hasName(controllers, PORTRAIT));
}

int chooseController(
        int port,
        const std::vector<catalog::ControllerConfig>& controllers,
        const std::optional<std::string>& chosen,
        std::optional<bool> sixButtons,
        std::optional<bool> vertical) {
    if (controllers.empty()) return -1;
    bool automatic = supportsAutomatic(port, controllers);
    std::optional<std::string> name = chosen;
    if (!name && automatic) name = AUTOMATIC;

    auto first = [&](auto predicate) {
        auto found = std::find_if(controllers.begin(), controllers.end(), predicate);
        return found == controllers.end() ? 0 : static_cast<int>(found - controllers.begin());
    };
    if (automatic && name == AUTOMATIC) {
        if (hasName(controllers, PORTRAIT)) {
            return first([&](const auto& it) { return (it.name == PORTRAIT) == (vertical == true); });
        }
        if (sixButtons) {
            return first([&](const auto& it) { return (it.name == SIX_BUTTONS) == *sixButtons; });
        }
        return 0;
    }
    return first([&](const auto& it) { return name && it.name == *name; });
}

bool usesAutomatic(const std::vector<catalog::ControllerConfig>& port0Controllers, const std::optional<std::string>& chosen) {
    if (!supportsAutomatic(0, port0Controllers)) return false;
    return !chosen || *chosen == AUTOMATIC;
}

std::optional<std::string> segaIoSupport(const std::vector<uint8_t>& head, const std::string& fileName) {
    size_t base;
    if (textAt(head, 0x100, "SEGA") || textAt(head, 0x0, "SEGADISCSYSTEM")) {
        base = 0;
    } else if (textAt(head, 0x10, "SEGADISCSYSTEM")) {
        // A raw CD sector (2352 bytes) starts with 16 bytes of sync and address.
        base = 0x10;
    } else if (endsWithIgnoreCase(fileName, ".smd") || (head.size() > 9 && head[8] == 0xAA && head[9] == 0xBB)) {
        return smdIoSupport(head);
    } else {
        return std::nullopt;
    }
    size_t start = base + IO_SUPPORT_OFFSET;
    if (head.size() < start + IO_SUPPORT_LENGTH) return std::nullopt;
    return std::string(head.begin() + static_cast<long>(start), head.begin() + static_cast<long>(start + IO_SUPPORT_LENGTH));
}

bool segaSixButtons(const std::string& title, const std::optional<std::string>& ioSupport) {
    if (sixButtonTitles().contains(normalize(title))) return true;
    if (!ioSupport) return true;
    if (ioSupport->find('6') != std::string::npos) return true;
    return ioSupport->find('J') == std::string::npos;
}

std::optional<bool> arcadeSixButtons(const std::vector<int>& joypadButtons) {
    if (joypadButtons.empty()) return std::nullopt;
    // RETRO_DEVICE_ID_JOYPAD_ B, Y, A, X, L, R: the six buttons an arcade game can use.
    auto count = std::count_if(joypadButtons.begin(), joypadButtons.end(), [](int id) {
        return id == 0 || id == 1 || id == 8 || id == 9 || id == 10 || id == 11;
    });
    return count >= 5;
}

std::optional<bool> wonderSwanVertical(const std::vector<uint8_t>& footer) {
    if (footer.size() != static_cast<size_t>(WONDERSWAN_FOOTER_BYTES)) return std::nullopt;
    return (footer[6] & 1) == 1;
}

} // namespace lemuroid::input
