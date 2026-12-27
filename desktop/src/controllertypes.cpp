// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "controllertypes.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string_view>

#include "input/controllers.h"
#include "library/filegroups.h"
#include "util/files.h"

namespace catalog = lemuroid::catalog;
namespace input = lemuroid::input;
using lemuroid::files::pathOf;

namespace app {

namespace {

std::vector<uint8_t> head(const std::filesystem::path& path, size_t size) {
    std::vector<uint8_t> bytes(size);
    std::ifstream file(path, std::ios::binary);
    file.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(size));
    bytes.resize(size_t(file.gcount()));
    return bytes;
}

std::vector<uint8_t> tail(const std::filesystem::path& path, size_t size) {
    std::ifstream file(path, std::ios::binary);
    std::vector<uint8_t> bytes(size);
    if (!file.seekg(-std::streamoff(size), std::ios::end) || !file.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(size))) return {};
    return bytes;
}

/** Of a cartridge, or of the first track that has them. */
std::optional<std::string> ioSupport(const std::string& path) {
    const auto file = pathOf(path);
    if (!lemuroid::files::lowercase(path).ends_with(".cue")) return input::segaIoSupport(head(file, input::SEGA_HEAD_BYTES), path);
    std::ifstream cue(file, std::ios::binary);
    for (const auto& track : lemuroid::filegroups::cueTracks({std::istreambuf_iterator<char>(cue), {}})) {
        if (auto found = input::segaIoSupport(head(file.parent_path() / pathOf(track), input::SEGA_HEAD_BYTES), track)) return found;
    }
    return std::nullopt;
}

} // namespace

ControllerTypes::ControllerTypes(const catalog::GameSystem& system, const std::string& title, const std::string& path,
                                 const std::vector<lemuroid::coreoptions::StoredValue>& choices)
        : system(&system) {
    for (const auto& port : system.cores.front().controllers) {
        const auto choice = std::ranges::find(choices, keyOf(system, port.port), &lemuroid::coreoptions::StoredValue::preferenceKey);
        if (choice != choices.end()) chosen[port.port] = choice->value;
        if (!input::supportsAutomatic(port.port, port.configs)) continue;
        // Arcade cores say it themselves.
        const auto has = [&](std::string_view controller) { return std::ranges::find(port.configs, controller, &catalog::ControllerConfig::touchControllerId) != port.configs.end(); };
        if (has("GENESIS_6")) sixButtons = input::segaSixButtons(title, ioSupport(path));
        if (has("WS_PORTRAIT")) vertical = input::wonderSwanVertical(tail(pathOf(path), input::WONDERSWAN_FOOTER_BYTES));
    }
    update();
}

void ControllerTypes::update() {
    now.clear();
    if (system == nullptr) return;
    for (const auto& port : system->cores.front().controllers) {
        const auto choice = chosen.find(port.port);
        const int index = input::chooseController(port.port, port.configs, choice != chosen.end() ? std::optional(choice->second) : std::nullopt, sixButtons, vertical);
        if (index >= 0) now[port.port] = &port.configs[size_t(index)];
    }
}

bool ControllerTypes::choose(const std::string& key, const std::string& name) {
    if (system == nullptr) return false;
    for (const auto& port : system->cores.front().controllers) {
        if (keyOf(*system, port.port) != key) continue;
        chosen[port.port] = name;
        update();
        return true;
    }
    return false;
}

void ControllerTypes::setSixButtons(std::optional<bool> six) {
    sixButtons = six;
    update();
}

std::string ControllerTypes::keyOf(const catalog::GameSystem& system, int port) {
    const auto* core = catalog::findCore(system.cores.front().coreId);
    return input::controllerPreferenceKey(system.dbName, core != nullptr ? core->coreName : "", port);
}

} // namespace app
