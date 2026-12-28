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

#ifndef LIBRETRODROID_VULKANAPI_H
#define LIBRETRODROID_VULKANAPI_H

#ifndef VK_NO_PROTOTYPES
#define VK_NO_PROTOTYPES
#endif
#include <vulkan/vulkan.h>

#include <functional>
#include <string>
#include <vector>

// VK_KHR_present_id and VK_KHR_present_wait, newer than the oldest headers this is built with.
#ifndef VK_KHR_present_wait
constexpr auto VK_STRUCTURE_TYPE_PRESENT_ID_KHR = VkStructureType(1000294000);
constexpr auto VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR = VkStructureType(1000294001);
constexpr auto VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR = VkStructureType(1000248000);
struct VkPresentIdKHR {
    VkStructureType sType;
    const void* pNext;
    uint32_t swapchainCount;
    const uint64_t* pPresentIds;
};
struct VkPhysicalDevicePresentIdFeaturesKHR {
    VkStructureType sType;
    void* pNext;
    VkBool32 presentId;
};
struct VkPhysicalDevicePresentWaitFeaturesKHR {
    VkStructureType sType;
    void* pNext;
    VkBool32 presentWait;
};
using PFN_vkWaitForPresentKHR = VkResult (VKAPI_PTR*)(VkDevice device, VkSwapchainKHR swapchain, uint64_t presentId, uint64_t timeout);
#endif

namespace libretrodroid {

/** The app's window, for Vulkan to draw on. */
struct VulkanWindow {
    /** Those that making its surface needs. */
    std::vector<const char*> instanceExtensions;
    /** Null: there is no window, pictures are only read back. */
    std::function<VkSurfaceKHR(VkInstance instance, PFN_vkGetInstanceProcAddr get)> createSurface;
    /** A phone's goes away with the app's screen, and setWindow() tells when there's another. */
    bool comesBack = false;
    /** Wait for the screen, or not (pictures may tear). */
    bool vsync = true;
    /** The graphics card the user chose, by its name; empty, or not there any more: the fastest one. */
    std::string card;
    /** Instead of the fastest one, the one that saves battery: a laptop's integrated one. */
    bool savesPower = false;
    /** An extension that the window's pictures are made with, if the driver has it, and what it wants to know. */
    const char* imagesExtension = nullptr;
    const void* imagesInfo = nullptr;
};

#define LIBRETRODROID_VULKAN_GLOBAL_FUNCTIONS(F) \
    F(vkCreateInstance) F(vkEnumerateInstanceExtensionProperties)

#define LIBRETRODROID_VULKAN_INSTANCE_FUNCTIONS(F) \
    F(vkCreateDevice) F(vkDestroyInstance) F(vkEnumerateDeviceExtensionProperties) F(vkEnumeratePhysicalDevices) \
    F(vkGetDeviceProcAddr) F(vkGetPhysicalDeviceFeatures) F(vkGetPhysicalDeviceMemoryProperties) \
    F(vkGetPhysicalDeviceProperties) F(vkGetPhysicalDeviceQueueFamilyProperties)

/** Only with a window. */
#define LIBRETRODROID_VULKAN_SURFACE_FUNCTIONS(F) \
    F(vkDestroySurfaceKHR) F(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) F(vkGetPhysicalDeviceSurfaceFormatsKHR) \
    F(vkGetPhysicalDeviceSurfacePresentModesKHR) F(vkGetPhysicalDeviceSurfaceSupportKHR)

#define LIBRETRODROID_VULKAN_DEVICE_FUNCTIONS(F) \
    F(vkAllocateCommandBuffers) F(vkAllocateDescriptorSets) F(vkAllocateMemory) F(vkBeginCommandBuffer) \
    F(vkBindBufferMemory) F(vkBindImageMemory) F(vkCmdBeginRenderPass) F(vkCmdBindDescriptorSets) \
    F(vkCmdBindIndexBuffer) F(vkCmdBindPipeline) F(vkCmdBindVertexBuffers) F(vkCmdBlitImage) F(vkCmdClearColorImage) \
    F(vkCmdCopyBufferToImage) F(vkCmdCopyImageToBuffer) F(vkCmdDraw) F(vkCmdDrawIndexed) F(vkCmdEndRenderPass) \
    F(vkCmdPipelineBarrier) F(vkCmdPushConstants) F(vkCmdSetScissor) F(vkCmdSetViewport) F(vkCreateBuffer) \
    F(vkCreateCommandPool) F(vkCreateDescriptorPool) F(vkCreateDescriptorSetLayout) F(vkCreateFence) \
    F(vkCreateFramebuffer) F(vkCreateGraphicsPipelines) F(vkCreateImage) F(vkCreateImageView) \
    F(vkCreatePipelineLayout) F(vkCreateRenderPass) F(vkCreateSampler) F(vkCreateSemaphore) \
    F(vkCreateShaderModule) F(vkDestroyBuffer) F(vkDestroyCommandPool) F(vkDestroyDescriptorPool) \
    F(vkDestroyDescriptorSetLayout) F(vkDestroyDevice) F(vkDestroyFence) F(vkDestroyFramebuffer) \
    F(vkDestroyImage) F(vkDestroyImageView) F(vkDestroyPipeline) F(vkDestroyPipelineLayout) \
    F(vkDestroyRenderPass) F(vkDestroySampler) F(vkDestroySemaphore) F(vkDestroyShaderModule) \
    F(vkDeviceWaitIdle) F(vkEndCommandBuffer) F(vkFreeMemory) F(vkGetBufferMemoryRequirements) \
    F(vkGetDeviceQueue) F(vkGetImageMemoryRequirements) F(vkMapMemory) F(vkQueueSubmit) F(vkResetCommandPool) \
    F(vkResetDescriptorPool) F(vkResetFences) F(vkUpdateDescriptorSets) F(vkWaitForFences)

/** Only with a window. */
#define LIBRETRODROID_VULKAN_SWAPCHAIN_FUNCTIONS(F) \
    F(vkAcquireNextImageKHR) F(vkCreateSwapchainKHR) F(vkDestroySwapchainKHR) F(vkGetSwapchainImagesKHR) \
    F(vkQueuePresentKHR)

/** Only with VulkanDevice::tellsWhenShown. */
#define LIBRETRODROID_VULKAN_SHOWN_FUNCTIONS(F) F(vkWaitForPresentKHR)

/** The driver's functions: nothing is linked to the Vulkan library, which computers may not have. */
struct VulkanFunctions {
    PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr = nullptr;
#define LIBRETRODROID_VULKAN_DECLARE(name) PFN_##name name = nullptr;
    LIBRETRODROID_VULKAN_GLOBAL_FUNCTIONS(LIBRETRODROID_VULKAN_DECLARE)
    LIBRETRODROID_VULKAN_INSTANCE_FUNCTIONS(LIBRETRODROID_VULKAN_DECLARE)
    LIBRETRODROID_VULKAN_SURFACE_FUNCTIONS(LIBRETRODROID_VULKAN_DECLARE)
    LIBRETRODROID_VULKAN_DEVICE_FUNCTIONS(LIBRETRODROID_VULKAN_DECLARE)
    LIBRETRODROID_VULKAN_SWAPCHAIN_FUNCTIONS(LIBRETRODROID_VULKAN_DECLARE)
    LIBRETRODROID_VULKAN_SHOWN_FUNCTIONS(LIBRETRODROID_VULKAN_DECLARE)
#undef LIBRETRODROID_VULKAN_DECLARE
};

} // namespace libretrodroid

#endif // LIBRETRODROID_VULKANAPI_H
