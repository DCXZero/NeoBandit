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

// NeoBandit: how the test core draws with Vulkan: the same picture as with OpenGL (see testcore.cpp).

#define VK_NO_PROTOTYPES
#include <array>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "libretro_vulkan.h"
#include "testcorehardware.h"

namespace {

[[noreturn]] void fail(const char* what) {
    std::fprintf(stderr, "test core: %s\n", what);
    std::abort();
}
void check(VkResult result, const char* what) {
    if (result != VK_SUCCESS) fail(what);
}

#define DEVICE_FUNCTIONS(F) \
    F(vkAllocateCommandBuffers) F(vkAllocateMemory) F(vkBeginCommandBuffer) F(vkBindImageMemory) F(vkCmdClearColorImage) \
    F(vkCmdCopyImage) F(vkCmdPipelineBarrier) F(vkCreateCommandPool) F(vkCreateFence) F(vkCreateImage) F(vkCreateImageView) \
    F(vkCreateSemaphore) F(vkDestroyCommandPool) F(vkDestroyFence) F(vkDestroyImage) F(vkDestroyImageView) \
    F(vkDestroySemaphore) F(vkDeviceWaitIdle) F(vkEndCommandBuffer) F(vkFreeMemory) F(vkGetFenceStatus) F(vkGetImageMemoryRequirements) \
    F(vkQueueSubmit) F(vkResetFences)
#define DECLARE(name) PFN_##name name;
DEVICE_FUNCTIONS(DECLARE)

const retro_hw_render_interface_vulkan* vulkan = nullptr;
VulkanTest mode;
unsigned made = 0;

struct Image {
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
};
struct Frame {
    VkCommandPool pool = VK_NULL_HANDLE;
    VkCommandBuffer commands = VK_NULL_HANDLE;
    VkFence done = VK_NULL_HANDLE;
    VkSemaphore drawn = VK_NULL_HANDLE, free = VK_NULL_HANDLE;
    bool used = false;
    Image picture, second;
    retro_vulkan_image shown {};
};
std::array<Frame, 32> frames;
/** The driver crashed: nothing is drawn until the app starts over. */
bool lost = false;
unsigned width = 0, height = 0;

template <typename T>
T instanceFunction(PFN_vkGetInstanceProcAddr get, VkInstance instance, const char* name) {
    return reinterpret_cast<T>(get(instance, name));
}

Image makeImage() {
    Image result;
    VkImageCreateInfo info {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    info.flags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT;
    info.imageType = VK_IMAGE_TYPE_2D;
    info.format = VK_FORMAT_R8G8B8A8_UNORM;
    info.extent = {width, height, 1};
    info.mipLevels = info.arrayLayers = 1;
    info.samples = VK_SAMPLE_COUNT_1_BIT;
    info.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    check(vkCreateImage(vulkan->device, &info, nullptr, &result.image), "no image");
    VkMemoryRequirements needs {};
    vkGetImageMemoryRequirements(vulkan->device, result.image, &needs);
    VkMemoryAllocateInfo memory {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    memory.allocationSize = needs.size;
    while (!(needs.memoryTypeBits & (1u << memory.memoryTypeIndex))) memory.memoryTypeIndex++;
    check(vkAllocateMemory(vulkan->device, &memory, nullptr, &result.memory), "no memory");
    check(vkBindImageMemory(vulkan->device, result.image, result.memory, 0), "no memory");
    return result;
}

void barrier(VkCommandBuffer commands, VkImage image, VkImageLayout before, VkImageLayout after, VkPipelineStageFlags to, VkAccessFlags used) {
    VkImageMemoryBarrier info {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    info.srcAccessMask = before == VK_IMAGE_LAYOUT_UNDEFINED ? 0 : VK_ACCESS_TRANSFER_WRITE_BIT;
    info.dstAccessMask = used;
    info.oldLayout = before;
    info.newLayout = after;
    info.srcQueueFamilyIndex = info.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    info.image = image;
    info.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, to, 0, 0, nullptr, 0, nullptr, 1, &info);
}

// How the app's Vulkan is made.

const VkApplicationInfo* applicationInfo() {
    static const VkApplicationInfo info {VK_STRUCTURE_TYPE_APPLICATION_INFO, nullptr, "test core", 1, nullptr, 0, VK_API_VERSION_1_1};
    return &info;
}

template <typename Create>
bool makeDevice(retro_vulkan_context* context, VkInstance instance, VkPhysicalDevice gpu, PFN_vkGetInstanceProcAddr get, Create create) {
    if (gpu == VK_NULL_HANDLE) return false;
    uint32_t count = 0;
    const auto families = instanceFunction<PFN_vkGetPhysicalDeviceQueueFamilyProperties>(get, instance, "vkGetPhysicalDeviceQueueFamilyProperties");
    families(gpu, &count, nullptr);
    std::vector<VkQueueFamilyProperties> all(count);
    families(gpu, &count, all.data());
    uint32_t family = 0;
    while (family < count && !(all[family].queueFlags & VK_QUEUE_GRAPHICS_BIT)) family++;
    const float priority = 1;
    VkDeviceQueueCreateInfo queue {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queue.queueFamilyIndex = family;
    queue.queueCount = 1;
    queue.pQueuePriorities = &priority;
    VkDeviceCreateInfo info {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    info.queueCreateInfoCount = 1;
    info.pQueueCreateInfos = &queue;
    context->gpu = gpu;
    context->device = create(&info);
    if (context->device == VK_NULL_HANDLE) return false;
    instanceFunction<PFN_vkGetDeviceQueue>(get, instance, "vkGetDeviceQueue")(context->device, family, 0, &context->queue);
    context->queue_family_index = context->presentation_queue_family_index = family;
    context->presentation_queue = context->queue;
    made++;
    return true;
}

bool createDevice(retro_vulkan_context* context, VkInstance instance, VkPhysicalDevice gpu, VkSurfaceKHR, PFN_vkGetInstanceProcAddr get,
                  const char** extensions, unsigned count, const char**, unsigned, const VkPhysicalDeviceFeatures* features) {
    return makeDevice(context, instance, gpu, get, [&](VkDeviceCreateInfo* info) {
        info->enabledExtensionCount = count;
        info->ppEnabledExtensionNames = extensions;
        info->pEnabledFeatures = features;
        VkDevice device = VK_NULL_HANDLE;
        instanceFunction<PFN_vkCreateDevice>(get, instance, "vkCreateDevice")(gpu, info, nullptr, &device);
        return device;
    });
}

VkInstance createInstance(PFN_vkGetInstanceProcAddr, const VkApplicationInfo* app, retro_vulkan_create_instance_wrapper_t create, void* opaque) {
    VkInstanceCreateInfo info {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    info.pApplicationInfo = app;
    made++;
    return create(opaque, &info);
}

bool createDevice2(retro_vulkan_context* context, VkInstance instance, VkPhysicalDevice gpu, VkSurfaceKHR, PFN_vkGetInstanceProcAddr get,
                   retro_vulkan_create_device_wrapper_t create, void* opaque) {
    return makeDevice(context, instance, gpu, get, [&](VkDeviceCreateInfo* info) { return create(gpu, opaque, info); });
}

void destroyDevice() { made = 0; }

/** The core is told that its device goes, before it goes itself. */
const struct AtEnd {
    ~AtEnd() {
        if (made != 0) fail("destroy_device wasn't called");
    }
} atEnd;

retro_hw_render_context_negotiation_interface_vulkan negotiation {
    RETRO_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_VULKAN, 2, applicationInfo, createDevice, destroyDevice, nullptr, nullptr};

} // namespace

void vulkanNegotiate(retro_environment_t environment, const VulkanTest& test) {
    mode = test;
    if (mode.negotiation == 0) return;
    retro_hw_render_context_negotiation_interface support {RETRO_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_VULKAN, 0};
    if (!environment(RETRO_ENVIRONMENT_GET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_SUPPORT, &support) || support.interface_version != 2) fail("no negotiation");
    negotiation.interface_version = mode.negotiation;
    if (mode.negotiation == 2) {
        negotiation.create_instance = createInstance;
        negotiation.create_device2 = createDevice2;
        negotiation.create_device = nullptr;
    }
    if (!environment(RETRO_ENVIRONMENT_SET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE, &negotiation)) fail("no negotiation");
}

void vulkanReset(retro_environment_t environment, unsigned maxWidth, unsigned maxHeight) {
    if (made != mode.negotiation) fail("the core's own device wasn't made");
    if (!environment(RETRO_ENVIRONMENT_GET_HW_RENDER_INTERFACE, &vulkan) || vulkan->interface_type != RETRO_HW_RENDER_INTERFACE_VULKAN) fail("no Vulkan interface");
#define LOAD(name) name = reinterpret_cast<PFN_##name>(vulkan->get_device_proc_addr(vulkan->device, #name));
    DEVICE_FUNCTIONS(LOAD)
    width = maxWidth;
    height = maxHeight;
    const auto mask = vulkan->get_sync_index_mask(vulkan->handle);
    for (uint32_t i = 0; i < frames.size(); i++) {
        auto& each = frames[i];
        each = {};
        if (!(mask & (1u << i))) continue;
        VkCommandPoolCreateInfo pool {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        pool.queueFamilyIndex = vulkan->queue_index;
        check(vkCreateCommandPool(vulkan->device, &pool, nullptr, &each.pool), "no pool");
        VkCommandBufferAllocateInfo buffer {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        buffer.commandPool = each.pool;
        buffer.commandBufferCount = 1;
        check(vkAllocateCommandBuffers(vulkan->device, &buffer, &each.commands), "no commands");
        const VkFenceCreateInfo fence {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, nullptr, VK_FENCE_CREATE_SIGNALED_BIT};
        check(vkCreateFence(vulkan->device, &fence, nullptr, &each.done), "no fence");
        const VkSemaphoreCreateInfo semaphore {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        check(vkCreateSemaphore(vulkan->device, &semaphore, nullptr, &each.drawn), "no semaphore");
        check(vkCreateSemaphore(vulkan->device, &semaphore, nullptr, &each.free), "no semaphore");
        each.picture = makeImage();
        each.second = makeImage();
        auto& view = each.shown.create_info;
        view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        view.image = each.picture.image;
        view.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view.format = VK_FORMAT_R8G8B8A8_UNORM;
        view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        check(vkCreateImageView(vulkan->device, &view, nullptr, &each.shown.image_view), "no view");
        each.shown.image_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    }
}

void vulkanDestroy() {
    lost = false;
    vkDeviceWaitIdle(vulkan->device);
    for (auto& each : frames) {
        for (const auto& image : {each.picture, each.second}) {
            vkDestroyImage(vulkan->device, image.image, nullptr);
            vkFreeMemory(vulkan->device, image.memory, nullptr);
        }
        vkDestroyImageView(vulkan->device, each.shown.image_view, nullptr);
        vkDestroySemaphore(vulkan->device, each.drawn, nullptr);
        vkDestroySemaphore(vulkan->device, each.free, nullptr);
        vkDestroyFence(vulkan->device, each.done, nullptr);
        vkDestroyCommandPool(vulkan->device, each.pool, nullptr);
        each = {};
    }
}

void vulkanDraw(const float (&back)[4], const float (&front)[4], int x, int y, unsigned frontWidth, unsigned frontHeight) {
    if (lost) return;
    const auto handle = vulkan->handle;
    auto& now = frames[vulkan->get_sync_index(handle)];
    vulkan->wait_sync_index(handle);
    if (!mode.commands) {
        // The app's turn for this index is over: so is what was given to the same queue before it.
        check(vkGetFenceStatus(vulkan->device, now.done), "its turn came with its last frame still being drawn");
        vkResetFences(vulkan->device, 1, &now.done);
    }
    VkCommandBufferBeginInfo begin {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    check(vkBeginCommandBuffer(now.commands, &begin), "no commands");
    const VkImageSubresourceRange whole {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    const auto clear = [&](VkImage image, const float (&color)[4]) {
        const VkClearColorValue value {{color[0], color[1], color[2], color[3]}};
        barrier(now.commands, image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
        vkCmdClearColorImage(now.commands, image, VK_IMAGE_LAYOUT_GENERAL, &value, 1, &whole);
        barrier(now.commands, image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT);
    };
    clear(now.picture.image, back);
    clear(now.second.image, front);
    VkImageCopy copy {};
    copy.srcSubresource = copy.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    copy.dstOffset = {x, y, 0};
    copy.extent = {frontWidth, frontHeight, 1};
    vkCmdCopyImage(now.commands, now.second.image, VK_IMAGE_LAYOUT_GENERAL, now.picture.image, VK_IMAGE_LAYOUT_GENERAL, 1, &copy);
    barrier(now.commands, now.picture.image, VK_IMAGE_LAYOUT_GENERAL, now.shown.image_layout, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
    check(vkEndCommandBuffer(now.commands), "no commands");

    vulkan->set_image(handle, &now.shown, mode.semaphores ? 1 : 0, &now.drawn, VK_QUEUE_FAMILY_IGNORED);
    if (mode.commands) {
        vulkan->set_command_buffers(handle, 1, &now.commands);
        return;
    }
    const VkPipelineStageFlags stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkSubmitInfo submit {VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &now.commands;
    if (mode.semaphores) {
        submit.signalSemaphoreCount = 1;
        submit.pSignalSemaphores = &now.drawn;
        submit.waitSemaphoreCount = now.used ? 1 : 0;
        submit.pWaitSemaphores = &now.free;
        submit.pWaitDstStageMask = &stage;
        vulkan->set_signal_semaphore(handle, now.free);
        now.used = true;
    }
    vulkan->lock_queue(handle);
    const auto result = vkQueueSubmit(vulkan->queue, 1, &submit, now.done);
    lost = result == VK_ERROR_DEVICE_LOST;
    if (!lost) check(result, "nothing submitted");
    vulkan->unlock_queue(handle);
}
