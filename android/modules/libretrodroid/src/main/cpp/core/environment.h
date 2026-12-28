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

#ifndef LIBRETRODROID_ENVIRONMENT_H
#define LIBRETRODROID_ENVIRONMENT_H

#define MODULE_NAME_CORE "Libretro Core"

#include <mutex>
#include <optional>
#include <vector>
#include <string>
#include <cstring>
#include <cmath>
#include <unordered_map>
#include <utility>
#include <array>

#include "libretro.h"
#include "log.h"
#include "rumblestate.h"

struct Variable {
public:
    std::string key;
    std::string value;
    std::string description;
};

struct Controller {
public:
    unsigned id = 0;
    std::string description;
};

class Environment {
public:
    static Environment& getInstance()
    {
        static Environment instance;
        return instance;
    }
    Environment(Environment const&) = delete;
    void operator=(Environment const&) = delete;

    static void callback_retro_log(enum retro_log_level level, const char *fmt, ...);

    static bool callback_set_rumble_state(
        unsigned port,
        enum retro_rumble_effect effect,
        uint16_t strength
    );

    static bool callback_environment(unsigned cmd, void *data);

    void setEnableVirtualFileSystem(bool value);
    bool isVirtualFileSystemEnabled() const { return useVirtualFileSystem; }
    void setEnableMicrophone(bool value);
    void setVideoEnabled(bool value);

private:
    Environment() {}

public:
    void initialize(
        const std::string &requiredSystemDirectory,
        const std::string &requiredSavesDirectory,
        retro_hw_get_current_framebuffer_t required_callback_get_current_framebuffer
    );

    void deinitialize();

    void updateVariable(const std::string &key, const std::string &value);

    void setLanguage(const std::string &androidLanguage);

    /** NeoBandit: the username told to cores (RETRO_ENVIRONMENT_GET_USERNAME); empty: none. */
    void setUsername(const std::string &value);

    float retrieveGameSpecificAspectRatio();

    bool handle_callback_set_rumble_state(
        unsigned port,
        enum retro_rumble_effect effect,
        uint16_t strength
    );

    bool handle_callback_environment(unsigned cmd, void *data);

    retro_hw_context_reset_t getHwContextReset() const;
    retro_hw_context_reset_t getHwContextDestroy() const;

    /** Null when the core has no disks to change. */
    const struct retro_disk_control_callback* getRetroDiskControlCallback() const;
    retro_keyboard_event_t getKeyboardCallback() const;

    /** Before the core is loaded: it may draw with Vulkan or Direct3D 11, and does if it can. NONE: only with OpenGL. */
    void setPreferredContext(retro_hw_context_type value) { preferred = value; }
    /** Known once the game is loaded. */
    bool isUseVulkan() const { return useHWAcceleration && drawsWith == RETRO_HW_CONTEXT_VULKAN; }
    bool isUseDirect3D() const { return useHWAcceleration && drawsWith == RETRO_HW_CONTEXT_D3D11; }
    /** How the core wants its graphics card set up; null if it doesn't mind. */
    const retro_hw_render_context_negotiation_interface* getNegotiation() const { return negotiation; }
    /** What the core draws through: before its context reset. */
    void setRenderInterface(const retro_hw_render_interface* value) { renderInterface = value; }

    int getPixelFormat() const;
    bool isUseHwAcceleration() const;
    bool isUseDepth() const;
    /** Desktop OpenGL: the core asked for a "core" context, known once the game is loaded. */
    bool wantsCoreProfile() const { return useHWAcceleration && coreProfile; }
    /** The OpenGL version it asked for. */
    std::pair<unsigned, unsigned> wantedGLVersion() const { return glVersion; }
    bool isUseStencil() const;
    bool isBottomLeftOrigin() const;

    float getScreenRotation() const;
    bool isScreenRotationUpdated() const;
    void clearScreenRotationUpdated();

    unsigned int getGameGeometryWidth() const;
    unsigned int getGameGeometryHeight() const;
    float getGameGeometryAspectRatio() const;
    bool isGameGeometryUpdated() const;
    void clearGameGeometryUpdated();
    /** NeoBandit: the frame rate and sound rate the core changed to since the last call, if it did. */
    bool takeUpdatedTiming(struct retro_system_timing* timing);

    std::array<libretrodroid::RumbleState, 4> & getLastRumbleStates();

    std::vector<struct Variable> getVariables() const;

    std::vector<std::vector<struct Controller>> getControllers() const;

    /** NeoBandit: the joypad buttons the core says the game uses on the first port (RETRO_DEVICE_ID_JOYPAD_*). */
    std::vector<unsigned> getJoypadButtons() const;
    /** NeoBandit: an FBNeo game with three punches and three kicks, which it puts in two rows. */
    bool hasPunchesAndKicks() const;

private:
    bool environment_handle_set_variables(const struct retro_variable* received);
    bool environment_handle_get_variable(struct retro_variable* requested);
    bool environment_handle_set_controller_info(const struct retro_controller_info* received);
    bool environment_handle_set_hw_render(struct retro_hw_render_callback* hw_render_callback);
    bool environment_handle_get_vfs_interface(struct retro_vfs_interface_info* vfs_interface_info);
    bool environment_handle_get_microphone_interface(struct retro_microphone_interface* microphone_interface);

private:
    retro_hw_context_reset_t hw_context_reset = nullptr;
    retro_hw_context_reset_t hw_context_destroy = nullptr;
    // NeoBandit: a copy, as in RetroArch: the core's own struct may be gone after the call.
    std::optional<struct retro_disk_control_callback> diskControl;
    retro_keyboard_event_t keyboardCallback = nullptr;

    std::string savesDirectory;
    std::string systemDirectory;
    retro_hw_get_current_framebuffer_t callback_get_current_framebuffer = nullptr;
    unsigned language = RETRO_LANGUAGE_ENGLISH;
    std::string username;
    bool useVirtualFileSystem = false;
    bool enableMicrophone = false;
    bool videoEnabled = true;

    int pixelFormat = RETRO_PIXEL_FORMAT_0RGB1555;
    bool useHWAcceleration = false;
    retro_hw_context_type preferred = RETRO_HW_CONTEXT_NONE, drawsWith = RETRO_HW_CONTEXT_NONE;
    const retro_hw_render_context_negotiation_interface* negotiation = nullptr;
    const retro_hw_render_interface* renderInterface = nullptr;
    bool useDepth = false;
    bool coreProfile = false;
    std::pair<unsigned, unsigned> glVersion { 0, 0 };
    bool useStencil = false;
    bool bottomLeftOrigin = false;

    float screenRotation = 0;
    bool screenRotationUpdated = false;

    bool gameGeometryUpdated = false;
    unsigned gameGeometryWidth = 0;
    unsigned gameGeometryHeight = 0;
    float gameGeometryAspectRatio = -1.0f;
    std::optional<struct retro_system_timing> updatedTiming;

    std::array<libretrodroid::RumbleState, 4> rumbleStates;

    std::unordered_map<std::string, struct Variable> variables;
    bool dirtyVariables = false;
    // NeoBandit: values set from the app's thread wait here; the emulation thread moves them into
    // [variables] (applyPendingVariables), so the core never reads a value while it's being changed.
    std::unordered_map<std::string, std::string> pendingVariables;
    mutable std::mutex variablesLock;
    void applyPendingVariables();

    std::vector<std::vector<struct Controller>> controllers;
    // Filled on the emulation thread, read from the app's.
    mutable std::mutex controllersLock;

    std::vector<unsigned> joypadButtons;
    bool punchesAndKicks = false;
    // Filled on the emulation thread, read from the app's.
    mutable std::mutex joypadButtonsLock;
};

#endif //LIBRETRODROID_ENVIRONMENT_H

