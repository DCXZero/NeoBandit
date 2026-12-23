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
#include <vector>

namespace libretrodroid {

/** The app's window, for Vulkan to draw on. */
struct VulkanWindow {
    /** Those that making its surface needs. */
    std::vector<const char*> instanceExtensions;
    /** Null: there is no window, pictures are only read back. */
    std::function<VkSurfaceKHR(VkInstance instance, PFN_vkGetInstanceProcAddr get)> createSurface;
    /** Wait for the screen, or not (pictures may tear). */
    bool vsync = true;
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
    F(vkCmdBindPipeline) F(vkCmdBindVertexBuffers) F(vkCmdBlitImage) F(vkCmdClearColorImage) \
    F(vkCmdCopyBufferToImage) F(vkCmdCopyImageToBuffer) F(vkCmdDraw) F(vkCmdEndRenderPass) \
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

/** The driver's functions: nothing is linked to the Vulkan library, which computers may not have. */
struct VulkanFunctions {
    PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr = nullptr;
#define LIBRETRODROID_VULKAN_DECLARE(name) PFN_##name name = nullptr;
    LIBRETRODROID_VULKAN_GLOBAL_FUNCTIONS(LIBRETRODROID_VULKAN_DECLARE)
    LIBRETRODROID_VULKAN_INSTANCE_FUNCTIONS(LIBRETRODROID_VULKAN_DECLARE)
    LIBRETRODROID_VULKAN_SURFACE_FUNCTIONS(LIBRETRODROID_VULKAN_DECLARE)
    LIBRETRODROID_VULKAN_DEVICE_FUNCTIONS(LIBRETRODROID_VULKAN_DECLARE)
    LIBRETRODROID_VULKAN_SWAPCHAIN_FUNCTIONS(LIBRETRODROID_VULKAN_DECLARE)
#undef LIBRETRODROID_VULKAN_DECLARE
};

} // namespace libretrodroid

#endif // LIBRETRODROID_VULKANAPI_H
