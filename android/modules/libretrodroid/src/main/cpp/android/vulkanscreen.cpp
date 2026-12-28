/*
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

#define VK_USE_PLATFORM_ANDROID_KHR
#include "graphics/vulkan/vulkandevice.h"

#include "vulkanscreen.h"

#include <android/native_window_jni.h>

#include "log.h"

namespace libretrodroid::vulkanscreen {

// Only the drawing thread uses it.
static ANativeWindow* current = nullptr;

std::string findDriver(bool onlyGood) {
    try {
        const VulkanDevice tried(nullptr, nullptr, false);
        LOGI("Vulkan: %s (%s)", tried.driver().c_str(), tried.isGood() ? "good" : "not good enough to choose it");
        return !onlyGood || tried.isGood() ? tried.driver() : std::string();
    } catch (const std::exception& problem) {
        LOGI("No Vulkan here: %s", problem.what());
        return {};
    }
}

std::shared_ptr<const VulkanWindow> window() {
    auto result = std::make_shared<VulkanWindow>();
    result->comesBack = true;
    result->instanceExtensions = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_ANDROID_SURFACE_EXTENSION_NAME};
    result->createSurface = [](VkInstance instance, PFN_vkGetInstanceProcAddr get) {
        VkSurfaceKHR surface = VK_NULL_HANDLE;
        const auto create = reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(get(instance, "vkCreateAndroidSurfaceKHR"));
        if (create == nullptr || current == nullptr) return surface;
        VkAndroidSurfaceCreateInfoKHR info {VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
        info.window = current;
        create(instance, &info, nullptr, &surface);
        return surface;
    };
    return result;
}

void setSurface(JNIEnv* env, jobject surface) {
    if (current != nullptr) ANativeWindow_release(current);
    current = surface != nullptr ? ANativeWindow_fromSurface(env, surface) : nullptr;
}

} // namespace libretrodroid::vulkanscreen
