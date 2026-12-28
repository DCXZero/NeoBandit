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

#ifndef LIBRETRODROID_VULKANDEVICE_H
#define LIBRETRODROID_VULKANDEVICE_H

#include <mutex>
#include <string>

#include "libretro_vulkan.h"
#include "vulkanapi.h"

namespace libretrodroid {

/**
 * The computer's Vulkan: its driver, graphics card and queue. A core that draws with Vulkan may choose
 * and make them itself (libretro's "negotiation"), with what our window needs added.
 */
class VulkanDevice {
public:
    using Negotiation = retro_hw_render_context_negotiation_interface_vulkan;

    /** [window] and [negotiation] may be null. Throws when there is no Vulkan to draw with. */
    VulkanDevice(const VulkanWindow* window, const Negotiation* negotiation, bool forCore);
    ~VulkanDevice();
    VulkanDevice(const VulkanDevice&) = delete;
    VulkanDevice& operator=(const VulkanDevice&) = delete;

    /** The memory's kind for [bits], with [wanted] properties and, if there is one, [preferred] too. */
    uint32_t memoryType(uint32_t bits, VkMemoryPropertyFlags wanted, VkMemoryPropertyFlags preferred = 0) const;

    /** Without a surface, wait for the next setWindow(). */
    bool windowComesBack() const { return window != nullptr && window->comesBack; }
    /** Before the window goes. */
    void dropSurface();
    /** The window took its surface away: another one. Nothing may use the old one any more. */
    void remakeSurface();

    /** The graphics cards here, by name, to choose one; those that are really the processor are left out. Empty: no Vulkan. */
    static std::vector<std::string> cards();

    /** For the automatic choice: a graphics card and a driver that games work better with than with OpenGL. */
    bool isGood() const;
    /** The graphics card's name and its driver's version. */
    std::string driver() const;

    /** Only if takesImagesInfo. */
    const void* imagesInfo() const { return window->imagesInfo; }

    /** Throws when [result] is an error. */
    static void check(VkResult result, const char* what);

    VulkanFunctions vk;
    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkPhysicalDevice gpu = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    uint32_t queueFamily = 0;
    /** The most pixels of a picture's side. */
    uint32_t largestPicture = 0;
    /** It can wait until a picture is on the screen (vkWaitForPresentKHR). */
    bool tellsWhenShown = false;
    /** VulkanWindow::imagesInfo can be used. */
    bool takesImagesInfo = false;
    /** The core draws from its own threads too: one at a time uses the queue. */
    std::recursive_mutex queueLock;

private:
    static VkInstance createInstanceForCore(void* self, const VkInstanceCreateInfo* info);
    static VkDevice createDeviceForCore(VkPhysicalDevice gpu, void* self, const VkDeviceCreateInfo* info);
    VkInstance createInstance(VkInstanceCreateInfo info);
    VkDevice createDevice(VkPhysicalDevice on, VkDeviceCreateInfo info);

    void makeInstance(const Negotiation* negotiation);
    VkPhysicalDevice chooseGpu();
    bool findQueueFamily(VkPhysicalDevice on, uint32_t* family) const;
    std::vector<const char*> neededDeviceExtensions(VkPhysicalDevice on);
    std::vector<VkExtensionProperties> extensionsOf(VkPhysicalDevice on) const;
    bool canTellWhenShown(VkPhysicalDevice on) const;
    bool makeDeviceWithCore(const Negotiation& negotiation);
    void makeDevice(bool forCore);
    void destroy();

    const VulkanWindow* window;
    void (*coreDestroyDevice)() = nullptr;
};

} // namespace libretrodroid

#endif // LIBRETRODROID_VULKANDEVICE_H
