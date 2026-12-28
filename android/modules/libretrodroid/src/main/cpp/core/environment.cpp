/*
 *     Copyright (C) 2020  Filippo Scognamiglio
 *
 *     This program is free software: you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation, either version 3 of the License, or
 *     (at your option) any later version.
 *
 *     This program is distributed in the hope that it will be useful,
 *     but WITHOUT ANY WARRANTY; without even the implied warranty of
 *     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *     GNU General Public License for more details.
 *
 *     You should have received a copy of the GNU General Public License
 *     along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#define MODULE_NAME_CORE "Libretro Core"

#include <algorithm>
#include <cctype>
#include <utility>
#include <vector>
#include <string>
#include <cstring>
#include <cmath>
#include <unordered_map>

#include "libretro.h"
#include "log.h"
#include "environment.h"
#include "platform.h"

void Environment::initialize(
    const std::string &requiredSystemDirectory,
    const std::string &requiredSavesDirectory,
    retro_hw_get_current_framebuffer_t required_callback_get_current_framebuffer
) {
    callback_get_current_framebuffer = required_callback_get_current_framebuffer;
    systemDirectory = requiredSystemDirectory;
    savesDirectory = requiredSavesDirectory;
}

void Environment::deinitialize() {
    callback_get_current_framebuffer = nullptr;
    hw_context_reset = nullptr;
    hw_context_destroy = nullptr;

    diskControl.reset();
    keyboardCallback = nullptr;

    savesDirectory = std::string();
    systemDirectory = std::string();
    language = RETRO_LANGUAGE_ENGLISH;

    pixelFormat = RETRO_PIXEL_FORMAT_0RGB1555;
    useHWAcceleration = false;
    preferred = drawsWith = RETRO_HW_CONTEXT_NONE;
    negotiation = nullptr;
    renderInterface = nullptr;
    useDepth = false;
    coreProfile = false;
    glVersion = { 0, 0 };
    useStencil = false;
    bottomLeftOrigin = false;
    screenRotation = 0;
    screenRotationUpdated = false;
    videoEnabled = true;

    gameGeometryUpdated = false;
    gameGeometryWidth = 0;
    gameGeometryHeight = 0;
    gameGeometryAspectRatio = -1.0f;
    updatedTiming.reset();

    {
        // Another game starts from its own options and controllers.
        std::lock_guard<std::mutex> lock(variablesLock);
        variables.clear();
        pendingVariables.clear();
        dirtyVariables = false;
    }
    {
        std::lock_guard<std::mutex> lock(controllersLock);
        controllers.clear();
    }

    rumbleStates.fill(libretrodroid::RumbleState {});

    std::lock_guard<std::mutex> lock(joypadButtonsLock);
    joypadButtons.clear();
    punchesAndKicks = false;
}

void Environment::updateVariable(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(variablesLock);
    pendingVariables[key] = value;
}

// NeoBandit: called with variablesLock held, on the emulation thread.
void Environment::applyPendingVariables() {
    for (auto& pending : pendingVariables) {
        auto& current = variables[pending.first];
        current.key = pending.first;
        if (pending.second != current.value) {
            current.value = pending.second;
            dirtyVariables = true;
        }
    }
    pendingVariables.clear();
}

bool Environment::environment_handle_set_variables(const struct retro_variable* received) {
    if (received == nullptr) return true;
    std::lock_guard<std::mutex> lock(variablesLock);
    applyPendingVariables();
    unsigned count = 0;
    while (received[count].key != nullptr) {
        std::string key(received[count].key);
        std::string description(received[count].value != nullptr ? received[count].value : "");
        LOGD("Received variable %s: %s", key.c_str(), description.c_str());

        // "Description; first value|second value|...": the first one is the default.
        std::string value;
        auto separator = description.find(';');
        if (separator != std::string::npos) {
            auto start = description.find_first_not_of(' ', separator + 1);
            if (start != std::string::npos) value = description.substr(start, description.find('|', start) - start);
        }

        auto currentVariable = variables[key];
        currentVariable.key = key;
        currentVariable.description = description;

        if (currentVariable.value.empty()) {
            currentVariable.value = value;
        }

        variables[key] = currentVariable;
        LOGD("Assigning variable %s: %s", currentVariable.key.c_str(), currentVariable.value.c_str());

        count++;
    }

    return true;
}

bool Environment::environment_handle_get_variable(struct retro_variable* requested) {
    if (requested == nullptr || requested->key == nullptr) return false;
    LOGD("Variable requested %s", requested->key);
    std::lock_guard<std::mutex> lock(variablesLock);
    applyPendingVariables();
    auto foundVariable = variables.find(std::string(requested->key));

    if (foundVariable == variables.end()) {
        return false;
    }

    requested->value = foundVariable->second.value.c_str();
    return true;
}

bool Environment::environment_handle_set_controller_info(const struct retro_controller_info* received) {
    std::lock_guard<std::mutex> lock(controllersLock);
    controllers.clear();
    if (received == nullptr) return true;

    unsigned player = 0;
    while (received[player].types != nullptr) {

        auto currentPlayer = received[player];

        controllers.emplace_back();

        unsigned controller = 0;
        while (controller < currentPlayer.num_types && currentPlayer.types[controller].desc != nullptr) {
            auto currentController = currentPlayer.types[controller];
            LOGD("Received controller for player %d: %d %s", player, currentController.id, currentController.desc);

            controllers[player].push_back(Controller { currentController.id, currentController.desc });
            controller++;
        }

        player++;
    }

    return true;
}

bool Environment::environment_handle_set_hw_render(struct retro_hw_render_callback* hw_render_callback) {
    if (hw_render_callback == nullptr) return false;
    // NeoBandit: saying no lets the core try its next renderer (accepting one that isn't here would
    // crash it at its first frame).
    switch (hw_render_callback->context_type) {
        case RETRO_HW_CONTEXT_OPENGL:
        case RETRO_HW_CONTEXT_OPENGL_CORE:
            break;
        case RETRO_HW_CONTEXT_VULKAN:
        case RETRO_HW_CONTEXT_D3D11:
            if (hw_render_callback->context_type != preferred) return false;
            break;
#ifndef LEMUROID_DESKTOP_GL
        case RETRO_HW_CONTEXT_OPENGLES2:
        case RETRO_HW_CONTEXT_OPENGLES3:
        case RETRO_HW_CONTEXT_OPENGLES_VERSION:
            break;
#endif
        default:
            LOGW("The core asked for a renderer that isn't supported: %d", hw_render_callback->context_type);
            return false;
    }

    useHWAcceleration = true;
    useDepth = hw_render_callback->depth;
    coreProfile = hw_render_callback->context_type == RETRO_HW_CONTEXT_OPENGL_CORE;
    glVersion = { hw_render_callback->version_major, hw_render_callback->version_minor };
    drawsWith = hw_render_callback->context_type;
    const bool newer = isUseVulkan() || isUseDirect3D();
    if (newer) LOGI("The core draws with %s", isUseVulkan() ? "Vulkan" : "Direct3D 11");
    else LOGI("The core draws with OpenGL %u.%u%s", glVersion.first, glVersion.second, coreProfile ? " (core)" : "");
    useStencil = hw_render_callback->stencil;
    // Their pictures start at the top.
    bottomLeftOrigin = hw_render_callback->bottom_left_origin && !newer;

    hw_context_destroy = hw_render_callback->context_destroy;
    hw_context_reset = hw_render_callback->context_reset;
    hw_render_callback->get_current_framebuffer = callback_get_current_framebuffer;
    hw_render_callback->get_proc_address = &libretrodroid::platform::glProcAddress;

    return true;
}

bool Environment::environment_handle_get_vfs_interface(struct retro_vfs_interface_info* vfsInterfaceInfo) {
    if (!useVirtualFileSystem) {
        return false;
    }

    return libretrodroid::platform::vfsInterface(vfsInterfaceInfo);
}

bool Environment::environment_handle_get_microphone_interface(struct retro_microphone_interface* microphone_interface) {
    if (!enableMicrophone) {
        return false;
    }

    return libretrodroid::platform::microphoneInterface(microphone_interface);
}

void Environment::callback_retro_log(enum retro_log_level level, const char *fmt, ...) {
    va_list argptr;
    va_start(argptr, fmt);

    switch (level) {
#if VERBOSE_LOGGING
        case RETRO_LOG_DEBUG:
            libretrodroid::platform::log(libretrodroid::platform::LogLevel::Debug, MODULE_NAME_CORE, fmt, argptr);
            break;
#endif
        case RETRO_LOG_INFO:
            libretrodroid::platform::log(libretrodroid::platform::LogLevel::Info, MODULE_NAME_CORE, fmt, argptr);
            break;
        case RETRO_LOG_WARN:
            libretrodroid::platform::log(libretrodroid::platform::LogLevel::Warn, MODULE_NAME_CORE, fmt, argptr);
            break;
        case RETRO_LOG_ERROR:
            libretrodroid::platform::log(libretrodroid::platform::LogLevel::Error, MODULE_NAME_CORE, fmt, argptr);
            break;
        default:
            // Log nothing in here.
            break;
    }

    va_end(argptr);
}

bool Environment::callback_set_rumble_state(unsigned port, enum retro_rumble_effect effect, uint16_t strength) {
    return Environment::getInstance().handle_callback_set_rumble_state(port, effect, strength);
}

bool Environment::handle_callback_set_rumble_state(unsigned port, enum retro_rumble_effect effect, uint16_t strength) {
    LOGV("Setting rumble strength for port %i to %i", port, strength);
    if (port > 3) return false;

    if (effect == RETRO_RUMBLE_STRONG) {
        rumbleStates[port].strengthStrong = strength;
    } else if (effect == RETRO_RUMBLE_WEAK) {
        rumbleStates[port].strengthWeak = strength;
    }

    return true;
}

bool Environment::callback_environment(unsigned cmd, void *data) {
    return Environment::getInstance().handle_callback_environment(cmd, data);
}

bool Environment::handle_callback_environment(unsigned cmd, void *data) {
    switch (cmd) {
        case RETRO_ENVIRONMENT_GET_CAN_DUPE:
            *((bool*) data) = true;
            return true;

        case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
            LOGD("Called SET_PIXEL_FORMAT");
            pixelFormat = *static_cast<enum retro_pixel_format *>(data);
            return true;
        }

        case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS: {
            LOGD("Called SET_INPUT_DESCRIPTORS");
            // NeoBandit: kept so the app can pick a layout for the game (arcade: 4 or 6 buttons).
            std::lock_guard<std::mutex> lock(joypadButtonsLock);
            joypadButtons.clear();
            punchesAndKicks = false;
            auto descriptors = static_cast<const struct retro_input_descriptor*>(data);
            for (auto d = descriptors; d != nullptr && d->description != nullptr; d++) {
                bool isJoypad = (d->device & RETRO_DEVICE_MASK) == RETRO_DEVICE_JOYPAD;
                if (d->port != 0 || !isJoypad || d->id > RETRO_DEVICE_ID_JOYPAD_R3) continue;
                // FBNeo's macros ("Buttons AB", "Buttons 3x Punch"...) press other buttons together:
                // not buttons of their own (Neo Geo games have 4 buttons plus 4 macros).
                if (strncmp(d->description, "Buttons ", 8) == 0) {
                    punchesAndKicks |= strncmp(d->description, "Buttons 3x Punch", 16) == 0;
                    continue;
                }
                if (std::find(joypadButtons.begin(), joypadButtons.end(), d->id) == joypadButtons.end()) {
                    joypadButtons.push_back(d->id);
                }
            }
            return true;
        }

        case RETRO_ENVIRONMENT_GET_VARIABLE:
            LOGD("Called RETRO_ENVIRONMENT_GET_VARIABLE");
            return environment_handle_get_variable(static_cast<struct retro_variable*>(data));

        case RETRO_ENVIRONMENT_SET_VARIABLES:
            LOGD("Called RETRO_ENVIRONMENT_SET_VARIABLES");
            return environment_handle_set_variables(static_cast<const struct retro_variable*>(data));

        case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: {
            std::lock_guard<std::mutex> lock(variablesLock);
            applyPendingVariables();
            LOGD("Called RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE. Is dirty?: %d", dirtyVariables);
            *((bool*) data) = dirtyVariables;
            dirtyVariables = false;
            return true;
        }

        case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER: {
            LOGD("Called RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER");
            if (preferred != RETRO_HW_CONTEXT_NONE) {
                *((unsigned*) data) = preferred;
                return true;
            }
#ifdef LEMUROID_DESKTOP_GL
            *((unsigned*) data) = retro_hw_context_type::RETRO_HW_CONTEXT_OPENGL;
#else
            *((unsigned*) data) = retro_hw_context_type::RETRO_HW_CONTEXT_OPENGLES3;
#endif
            return true;
        }

        case RETRO_ENVIRONMENT_GET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_SUPPORT: {
            // Vulkan's second version is the last one there is.
            auto* asked = static_cast<retro_hw_render_context_negotiation_interface*>(data);
            if (preferred != RETRO_HW_CONTEXT_VULKAN || asked->interface_type != RETRO_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_VULKAN) return false;
            asked->interface_version = 2;
            return true;
        }

        case RETRO_ENVIRONMENT_SET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE: {
            const auto* given = static_cast<const retro_hw_render_context_negotiation_interface*>(data);
            if (preferred != RETRO_HW_CONTEXT_VULKAN || given->interface_type != RETRO_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_VULKAN) return false;
            negotiation = given;
            return true;
        }

        case RETRO_ENVIRONMENT_GET_HW_RENDER_INTERFACE:
            if (renderInterface == nullptr) return false;
            *static_cast<const retro_hw_render_interface**>(data) = renderInterface;
            return true;

        case RETRO_ENVIRONMENT_SET_HW_RENDER:
            LOGD("Called RETRO_ENVIRONMENT_SET_HW_RENDER");
            return environment_handle_set_hw_render(static_cast<struct retro_hw_render_callback*>(data));

        case RETRO_ENVIRONMENT_GET_RUMBLE_INTERFACE:
            LOGD("Called RETRO_ENVIRONMENT_GET_RUMBLE_INTERFACE");
            ((struct retro_rumble_interface*) data)->set_rumble_state = &callback_set_rumble_state;
            return true;

        case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
            LOGD("Called RETRO_ENVIRONMENT_GET_LOG_INTERFACE");
            ((struct retro_log_callback*) data)->log = &callback_retro_log;
            return true;

        case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
            LOGD("Called RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY");
            *(const char**) data = savesDirectory.c_str();
            return !savesDirectory.empty();

        case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
            LOGD("Called RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY");
            *(const char**) data = systemDirectory.c_str();
            return !systemDirectory.empty();

        case RETRO_ENVIRONMENT_SET_ROTATION: {
            LOGD("Called RETRO_ENVIRONMENT_SET_ROTATION");
            unsigned screenRotationIndex = (*static_cast<unsigned*>(data));
            screenRotation = screenRotationIndex * (float) (-M_PI / 2.0);
            screenRotationUpdated = true;
            return true;
        }

        case RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE: {
            LOGD("Called RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE");
            diskControl.reset();
            if (data != nullptr) diskControl = *static_cast<const struct retro_disk_control_callback*>(data);
            // Gearcoleco sends one without functions.
            if (diskControl && (diskControl->get_num_images == nullptr || diskControl->get_image_index == nullptr)) diskControl.reset();
            return true;
        }

        case RETRO_ENVIRONMENT_SET_KEYBOARD_CALLBACK: {
            LOGD("Called RETRO_ENVIRONMENT_SET_KEYBOARD_CALLBACK");
            auto callback = static_cast<const struct retro_keyboard_callback*>(data);
            keyboardCallback = callback ? callback->callback : nullptr;
            return true;
        }

        case RETRO_ENVIRONMENT_GET_PERF_INTERFACE:
            LOGD("Called RETRO_ENVIRONMENT_GET_PERF_INTERFACE");
            return false;

        case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
        case RETRO_ENVIRONMENT_SET_GEOMETRY: {
            if (data == nullptr) return false;
            const struct retro_game_geometry *geometry = cmd == RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO
                ? &static_cast<const struct retro_system_av_info *>(data)->geometry
                : static_cast<const struct retro_game_geometry *>(data);
            gameGeometryHeight = geometry->base_height;
            gameGeometryWidth = geometry->base_width;
            gameGeometryAspectRatio = geometry->aspect_ratio;
            gameGeometryUpdated = true;
            if (cmd == RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO) {
                updatedTiming = static_cast<const struct retro_system_av_info *>(data)->timing;
            }
            return true;
        }

        case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
            LOGD("Called RETRO_ENVIRONMENT_SET_CONTROLLER_INFO");
            return environment_handle_set_controller_info(static_cast<const struct retro_controller_info*>(data));

        case RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE:
            LOGD("Called RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE");
            // NeoBandit: during fast-forward, frames that won't be shown are run with video disabled,
            // so cores that support it can skip drawing them (bit 0: video, bit 1: audio).
            if (data != nullptr) {
                *static_cast<int*>(data) = (videoEnabled ? 1 : 0) | 2;
            }
            return true;

        case RETRO_ENVIRONMENT_GET_LANGUAGE:
            LOGD("Called RETRO_ENVIRONMENT_GET_LANGUAGE");
            *((unsigned*) data) = language;
            return true;

        case RETRO_ENVIRONMENT_GET_USERNAME:
            LOGD("Called RETRO_ENVIRONMENT_GET_USERNAME");
            if (username.empty() || data == nullptr) return false;
            *static_cast<const char**>(data) = username.c_str();
            return true;

        case RETRO_ENVIRONMENT_GET_VFS_INTERFACE:
            LOGD("Called RETRO_ENVIRONMENT_GET_VFS_INTERFACE");
            return environment_handle_get_vfs_interface(static_cast<struct retro_vfs_interface_info*>(data));

        case RETRO_ENVIRONMENT_GET_MICROPHONE_INTERFACE:
            LOGD("Called RETRO_ENVIRONMENT_GET_MICROPHONE_INTERFACE");
            return environment_handle_get_microphone_interface(static_cast<struct retro_microphone_interface*>(data));

        default:
            LOGD("callback environment has been called: %u", cmd);
            return false;
    }
}

void Environment::setUsername(const std::string& value) {
    username = value;
}

void Environment::setLanguage(const std::string& androidLanguage) {
    // androidLanguage is a BCP 47 tag (e.g. "pt-BR", "zh-Hans-CN") or a bare language code.
    std::vector<std::string> parts;
    size_t start = 0;
    while (start <= androidLanguage.size()) {
        size_t end = androidLanguage.find_first_of("-_", start);
        if (end == std::string::npos) end = androidLanguage.size();
        std::string part = androidLanguage.substr(start, end - start);
        for (auto& c : part) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        parts.push_back(part);
        start = end + 1;
    }
    if (parts.empty() || parts[0].empty()) return;

    const std::string& primary = parts[0];
    auto hasSubtag = [&parts](const std::string& value) {
        for (size_t i = 1; i < parts.size(); i++) {
            if (parts[i] == value) return true;
        }
        return false;
    };

    if (primary == "zh") {
        bool simplified = hasSubtag("hans") || (!hasSubtag("hant") && (hasSubtag("cn") || hasSubtag("sg")));
        language = simplified ? RETRO_LANGUAGE_CHINESE_SIMPLIFIED : RETRO_LANGUAGE_CHINESE_TRADITIONAL;
        return;
    }
    if (primary == "pt") {
        language = hasSubtag("br") ? RETRO_LANGUAGE_PORTUGUESE_BRAZIL : RETRO_LANGUAGE_PORTUGUESE_PORTUGAL;
        return;
    }
    if (primary == "en") {
        language = hasSubtag("gb") ? RETRO_LANGUAGE_BRITISH_ENGLISH : RETRO_LANGUAGE_ENGLISH;
        return;
    }

    static const std::unordered_map<std::string, unsigned> languages {
            { "ja", RETRO_LANGUAGE_JAPANESE },
            { "jp", RETRO_LANGUAGE_JAPANESE },
            { "fr", RETRO_LANGUAGE_FRENCH },
            { "es", RETRO_LANGUAGE_SPANISH },
            { "de", RETRO_LANGUAGE_GERMAN },
            { "it", RETRO_LANGUAGE_ITALIAN },
            { "nl", RETRO_LANGUAGE_DUTCH },
            { "ru", RETRO_LANGUAGE_RUSSIAN },
            { "ko", RETRO_LANGUAGE_KOREAN },
            { "eo", RETRO_LANGUAGE_ESPERANTO },
            { "pl", RETRO_LANGUAGE_POLISH },
            { "vi", RETRO_LANGUAGE_VIETNAMESE },
            { "ar", RETRO_LANGUAGE_ARABIC },
            { "el", RETRO_LANGUAGE_GREEK },
            { "tr", RETRO_LANGUAGE_TURKISH },
            { "sk", RETRO_LANGUAGE_SLOVAK },
            { "fa", RETRO_LANGUAGE_PERSIAN },
            { "he", RETRO_LANGUAGE_HEBREW },
            { "iw", RETRO_LANGUAGE_HEBREW },
            { "ast", RETRO_LANGUAGE_ASTURIAN },
            { "fi", RETRO_LANGUAGE_FINNISH },
            { "id", RETRO_LANGUAGE_INDONESIAN },
            { "in", RETRO_LANGUAGE_INDONESIAN },
            { "sv", RETRO_LANGUAGE_SWEDISH },
            { "uk", RETRO_LANGUAGE_UKRAINIAN },
            { "cs", RETRO_LANGUAGE_CZECH },
            { "ca", RETRO_LANGUAGE_CATALAN },
            { "hu", RETRO_LANGUAGE_HUNGARIAN },
            { "be", RETRO_LANGUAGE_BELARUSIAN },
    };

    auto it = languages.find(primary);
    if (it != languages.end()) {
        language = it->second;
    }
}

retro_hw_context_reset_t Environment::getHwContextReset() const {
    return hw_context_reset;
}

retro_hw_context_reset_t Environment::getHwContextDestroy() const {
    return hw_context_destroy;
}

retro_keyboard_event_t Environment::getKeyboardCallback() const {
    return keyboardCallback;
}

const struct retro_disk_control_callback* Environment::getRetroDiskControlCallback() const {
    return diskControl ? &*diskControl : nullptr;
}

bool Environment::takeUpdatedTiming(struct retro_system_timing* timing) {
    if (!updatedTiming) return false;
    *timing = *updatedTiming;
    updatedTiming.reset();
    return true;
}

int Environment::getPixelFormat() const {
    return pixelFormat;
}

bool Environment::isUseHwAcceleration() const {
    return useHWAcceleration;
}

bool Environment::isUseDepth() const {
    return useDepth;
}

bool Environment::isUseStencil() const {
    return useStencil;
}

bool Environment::isBottomLeftOrigin() const {
    return bottomLeftOrigin;
}

float Environment::getScreenRotation() const {
    return screenRotation;
}

bool Environment::isGameGeometryUpdated() const {
    return gameGeometryUpdated;
}

void Environment::clearGameGeometryUpdated() {
    gameGeometryUpdated = false;
}

unsigned int Environment::getGameGeometryWidth() const {
    return gameGeometryWidth;
}

unsigned int Environment::getGameGeometryHeight() const {
    return gameGeometryHeight;
}

float Environment::getGameGeometryAspectRatio() const {
    return gameGeometryAspectRatio;
}

std::vector<struct Variable> Environment::getVariables() const {
    std::vector<struct Variable> result;

    // NeoBandit: read from the app's thread: a copy, with the values still waiting for the core.
    std::lock_guard<std::mutex> lock(variablesLock);
    std::for_each(
        variables.begin(),
        variables.end(),
        [&](const std::pair<const std::string, struct Variable>& item) {
            struct Variable variable = item.second;
            auto pending = pendingVariables.find(item.first);
            if (pending != pendingVariables.end()) variable.value = pending->second;
            result.push_back(variable);
        }
    );
    for (auto& pending : pendingVariables) {
        if (variables.find(pending.first) == variables.end()) {
            struct Variable variable;
            variable.key = pending.first;
            variable.value = pending.second;
            result.push_back(variable);
        }
    }

    std::sort(
        result.begin(),
        result.end(),
        [](const struct Variable& v1, const struct Variable& v2) {
            return v1.key < v2.key;
        }
    );

    return result;
}

std::vector<std::vector<struct Controller>> Environment::getControllers() const {
    std::lock_guard<std::mutex> lock(controllersLock);
    return controllers;
}

std::vector<unsigned> Environment::getJoypadButtons() const {
    std::lock_guard<std::mutex> lock(joypadButtonsLock);
    return joypadButtons;
}

bool Environment::hasPunchesAndKicks() const {
    std::lock_guard<std::mutex> lock(joypadButtonsLock);
    return punchesAndKicks;
}

float Environment::retrieveGameSpecificAspectRatio() {
    if (getGameGeometryAspectRatio() > 0) {
        return getGameGeometryAspectRatio();
    }

    if (getGameGeometryWidth() > 0 && getGameGeometryHeight() > 0) {
        return (float) getGameGeometryWidth() / (float) getGameGeometryHeight();
    }

    return -1.0f;
}

bool Environment::isScreenRotationUpdated() const {
    return screenRotationUpdated;
}

void Environment::clearScreenRotationUpdated() {
    screenRotationUpdated = false;
}

std::array<libretrodroid::RumbleState, 4>& Environment::getLastRumbleStates() {
    return rumbleStates;
}

void Environment::setEnableVirtualFileSystem(bool value) {
    this->useVirtualFileSystem = value;
}

void Environment::setVideoEnabled(bool value) {
    videoEnabled = value;
}

void Environment::setEnableMicrophone(bool value) {
    this->enableMicrophone = value;
}
