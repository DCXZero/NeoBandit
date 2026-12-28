// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#ifdef _WIN32
#define VK_USE_PLATFORM_WIN32_KHR
#else
#define VK_USE_PLATFORM_XCB_KHR
#endif
#include "graphics/vulkan/vulkandevice.h"

#include "vulkanwindow.h"

#include <QGuiApplication>
#include <SDL3/SDL_power.h>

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

VulkanCard vulkanCard(const VulkanWindow& window) {
    try {
        const libretrodroid::VulkanDevice tried(&window, nullptr, false);
        VkPhysicalDeviceProperties about {};
        tried.vk.vkGetPhysicalDeviceProperties(tried.gpu, &about);
        return {about.deviceName, tried.isGood()};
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

std::vector<std::string> graphicsCards() { return libretrodroid::VulkanDevice::cards(); }

} // namespace app
