// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#ifdef _WIN32
#define VK_USE_PLATFORM_WIN32_KHR
#else
#define VK_USE_PLATFORM_XCB_KHR
#endif
#include "graphics/vulkan/vulkandevice.h"
#ifdef _WIN32
#include "graphics/direct3d/direct3dwindow.h"
#endif

#include "graphicsapi.h"

#include <QGuiApplication>
#include <SDL3/SDL_power.h>

#include <algorithm>
#include <mutex>

#include "platform_sdl.h"

using libretrodroid::VulkanWindow;

namespace app {

CardChoice cardChoice(const std::string& chosen) {
    return {chosen, chosen.empty() && SDL_GetPowerInfo(nullptr, nullptr) == SDL_POWERSTATE_ON_BATTERY};
}

std::shared_ptr<const VulkanWindow> vulkanWindow(unsigned long long id, bool vsync, const CardChoice& card) {
    auto result = std::make_shared<VulkanWindow>();
    result->vsync = vsync;
    result->card = card.name;
    result->savesPower = card.savesPower;
#ifdef _WIN32
    result->instanceExtensions = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME};
    // Full screen stays a window like any other, as in RetroArch: the driver would take the whole screen for
    // itself, which flickers with each menu over the game, and shows it no sooner on Windows 10 and 11.
    static constexpr VkSurfaceFullScreenExclusiveInfoEXT SHARED_SCREEN {
        VK_STRUCTURE_TYPE_SURFACE_FULL_SCREEN_EXCLUSIVE_INFO_EXT, nullptr, VK_FULL_SCREEN_EXCLUSIVE_DISALLOWED_EXT};
    result->imagesExtension = VK_EXT_FULL_SCREEN_EXCLUSIVE_EXTENSION_NAME;
    result->imagesInfo = &SHARED_SCREEN;
    result->createSurface = [id](VkInstance instance, PFN_vkGetInstanceProcAddr get) {
        VkSurfaceKHR surface = VK_NULL_HANDLE;
        VkWin32SurfaceCreateInfoKHR info {};
        info.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
        info.hinstance = GetModuleHandleW(nullptr);
        info.hwnd = reinterpret_cast<HWND>(id);
        const auto create = reinterpret_cast<PFN_vkCreateWin32SurfaceKHR>(get(instance, "vkCreateWin32SurfaceKHR"));
        if (create != nullptr) create(instance, &info, nullptr, &surface);
        return surface;
    };
#else
    result->instanceExtensions = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_XCB_SURFACE_EXTENSION_NAME};
    result->createSurface = [id](VkInstance instance, PFN_vkGetInstanceProcAddr get) {
        VkSurfaceKHR surface = VK_NULL_HANDLE;
        // Always there: the app has no Wayland of its own.
        const auto* x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
        const auto create = reinterpret_cast<PFN_vkCreateXcbSurfaceKHR>(get(instance, "vkCreateXcbSurfaceKHR"));
        if (x11 == nullptr || create == nullptr) return surface;
        VkXcbSurfaceCreateInfoKHR info {};
        info.sType = VK_STRUCTURE_TYPE_XCB_SURFACE_CREATE_INFO_KHR;
        info.connection = x11->connection();
        info.window = xcb_window_t(id);
        create(instance, &info, nullptr, &surface);
        return surface;
    };
#endif
    return result;
}

namespace {

/** NVIDIA and, on Windows, Intel have their own way to put it in a number. */
std::string driverVersion(const VkPhysicalDeviceProperties& about) {
    constexpr uint32_t NVIDIA = 0x10de;
    const auto version = about.driverVersion;
    const auto two = [](uint32_t part) { return (part < 10 ? "0" : "") + std::to_string(part); };
    if (about.vendorID == NVIDIA) return std::to_string(version >> 22) + '.' + two(version >> 14 & 0xff) + '.' + two(version >> 6 & 0xff);
#ifdef _WIN32
    constexpr uint32_t INTEL = 0x8086;
    if (about.vendorID == INTEL) return std::to_string(version >> 14) + '.' + std::to_string(version & 0x3fff);
#endif
    return std::to_string(VK_VERSION_MAJOR(version)) + '.' + std::to_string(VK_VERSION_MINOR(version)) + '.' + std::to_string(VK_VERSION_PATCH(version));
}

std::mutex usedLock;
std::string used;

} // namespace

ApiCard cardOf(const VulkanWindow& window) {
    try {
        const libretrodroid::VulkanDevice tried(&window, nullptr, false);
        VkPhysicalDeviceProperties about {};
        tried.vk.vkGetPhysicalDeviceProperties(tried.gpu, &about);
        return {about.deviceName, driverVersion(about), tried.isGood()};
    } catch (const std::exception& problem) {
        logLine(std::string("No Vulkan here: ") + problem.what());
        return {};
    }
}

void wakeVulkan(const CardChoice& card) {
    VulkanWindow none;
    none.card = card.name;
    none.savesPower = card.savesPower;
    try {
        const libretrodroid::VulkanDevice woken(&none, nullptr, false);
    } catch (const std::exception& problem) {
        logLine(std::string("No Vulkan here: ") + problem.what());
    }
}

#ifdef _WIN32

std::shared_ptr<const libretrodroid::Direct3DWindow> direct3DWindow(GraphicsApi api, unsigned long long id, bool vsync, const CardChoice& card) {
    auto result = std::make_shared<libretrodroid::Direct3DWindow>();
    result->window = reinterpret_cast<HWND>(id);
    result->version = api == GraphicsApi::Direct3D12 ? 12 : 11;
    result->vsync = vsync;
    result->card = card.name;
    result->savesPower = card.savesPower;
    result->checked = qEnvironmentVariableIsSet("NEOBANDIT_CHECK_DIRECT3D");
    return result;
}

ApiCard cardOf(const libretrodroid::Direct3DWindow& window) {
    const auto name = libretrodroid::direct3DCard(window);
    return {name, {}, !name.empty()};
}

#else

std::shared_ptr<const libretrodroid::Direct3DWindow> direct3DWindow(GraphicsApi, unsigned long long, bool, const CardChoice&) { return nullptr; }
ApiCard cardOf(const libretrodroid::Direct3DWindow&) { return {}; }

#endif

const char* nameOf(GraphicsApi api) {
    switch (api) {
        case GraphicsApi::OpenGL: return "OpenGL";
        case GraphicsApi::Vulkan: return "Vulkan";
        case GraphicsApi::Direct3D11: return "Direct3D 11";
        case GraphicsApi::Direct3D12: return "Direct3D 12";
        default: return "";
    }
}

std::vector<std::string> graphicsCards() {
    auto names = libretrodroid::VulkanDevice::cards();
#ifdef _WIN32
    for (auto& name : libretrodroid::direct3DCards()) if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(std::move(name));
#endif
    return names;
}

void tellGraphics(const std::string& now) {
    logLine("Graphics: " + now);
    const std::lock_guard guard(usedLock);
    used = now;
}

std::string graphicsUsed() {
    const std::lock_guard guard(usedLock);
    return used;
}

} // namespace app
