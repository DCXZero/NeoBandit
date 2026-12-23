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

#include "platform_sdl.h"

using libretrodroid::VulkanWindow;

namespace app {

std::shared_ptr<const VulkanWindow> vulkanWindow(unsigned long long id, bool vsync) {
    auto result = std::make_shared<VulkanWindow>();
    result->vsync = vsync;
#ifdef _WIN32
    result->instanceExtensions = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME};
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

std::string vulkanCard(const VulkanWindow& window) {
    try {
        const libretrodroid::VulkanDevice tried(&window, nullptr, false);
        VkPhysicalDeviceProperties about {};
        tried.vk.vkGetPhysicalDeviceProperties(tried.gpu, &about);
        return about.deviceName;
    } catch (const std::exception& problem) {
        logLine(std::string("No Vulkan here: ") + problem.what());
        return {};
    }
}

} // namespace app
