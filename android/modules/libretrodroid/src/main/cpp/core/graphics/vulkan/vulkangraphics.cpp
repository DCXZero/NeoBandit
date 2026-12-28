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

#include "vulkangraphics.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "log.h"

namespace libretrodroid {

struct CompiledShader {
    const char* name;
    const uint32_t* vertex;
    size_t vertexSize;
    const uint32_t* fragment;
    size_t fragmentSize;
    /** "NAME:float|NAME:int", in the order of their numbers. */
    const char* constants;
};
#include "shaders.inc"

static_assert(sizeof(ShaderValues) == 13 * sizeof(float) && offsetof(ShaderValues, textureSize) == 16 && offsetof(ShaderValues, screenDensity) == 40,
              "as makeshaders.py lays it out");

static constexpr VkFormat SCREEN_FORMAT = VK_FORMAT_R8G8B8A8_UNORM;
static constexpr VkImageLayout READ = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
static constexpr VkImageLayout COPIED_FROM = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, COPIED_TO = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
static constexpr VkPipelineStageFlags READING = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, COPYING = VK_PIPELINE_STAGE_TRANSFER_BIT;
static constexpr VkPipelineStageFlags DRAWING = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
static constexpr VkImageSubresourceRange WHOLE {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
static constexpr VkImageSubresourceLayers WHOLE_LAYER {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
static constexpr uint32_t SETS_PER_POOL = 64;

template<typename Work>
void VulkanGraphics::orStop(Work work) {
    try {
        work();
    } catch (const std::exception& problem) {
        LOGE("%s", problem.what());
        broken = true;
        {
            // The driver may still work, and the core frees what it has without waiting any more.
            const std::lock_guard<std::recursive_mutex> lock(device.queueLock);
            vk.vkDeviceWaitIdle(device.device);
        }
        coreshield::crash();
    }
}

// Pictures and shaders

class VulkanGraphics::VulkanPicture : public Picture {
public:
    VulkanPicture(VulkanGraphics& owner, unsigned width, unsigned height, bool linear, bool mirrored)
        : Picture(width, height), linear(linear), mirrored(mirrored), owner(owner) {}
    ~VulkanPicture() override {
        // The core's picture is only borrowed.
        if (image.image != VK_NULL_HANDLE) owner.discard([&owner = owner, image = image] { owner.freeImage(image); });
    }

    void upload(const void* rows, size_t pitch) override {
        if (image.image != VK_NULL_HANDLE) owner.orStop([&] { copyRows(rows, pitch); });
    }

    void copyRows(const void* rows, size_t pitch) {
        const size_t row = size_t(width) * bytesPerPixel;
        const auto [bytes, offset] = owner.room(row * height);
        for (unsigned y = 0; y < height; y++) std::memcpy(bytes + y * row, static_cast<const uint8_t*>(rows) + y * pitch, std::min(row, pitch));
        const auto commands = owner.commands();
        owner.endPass();
        // What it had isn't needed.
        owner.barrier(image.image, VK_IMAGE_LAYOUT_UNDEFINED, COPIED_TO, READING, 0, COPYING, VK_ACCESS_TRANSFER_WRITE_BIT);
        VkBufferImageCopy copy {};
        copy.bufferOffset = offset;
        copy.imageSubresource = WHOLE_LAYER;
        copy.imageExtent = {width, height, 1};
        owner.vk.vkCmdCopyBufferToImage(commands, owner.frame().data.buffer, image.image, COPIED_TO, 1, &copy);
        owner.barrier(image.image, COPIED_TO, READ, COPYING, VK_ACCESS_TRANSFER_WRITE_BIT, READING, VK_ACCESS_SHADER_READ_BIT);
    }

    void setLinear(bool value) override { linear = value; }

    Image image;
    VkImageView view = VK_NULL_HANDLE;
    VkImageLayout layout = READ;
    size_t bytesPerPixel = 4;
    bool linear;
    const bool mirrored;

private:
    VulkanGraphics& owner;
};

class VulkanGraphics::VulkanShader : public Shader {
public:
    VulkanShader(VulkanGraphics& owner, const CompiledShader& code, const std::unordered_map<std::string, std::string>& values) : owner(owner) {
        std::string names = code.constants;
        while (!names.empty()) {
            const auto colon = names.find(':'), end = std::min(names.find('|'), names.size());
            const auto value = values.find(names.substr(0, colon));
            if (value != values.end()) {
                const auto number = uint32_t(numbers.size());
                uint32_t bits = 0;
                if (names.compare(colon + 1, end - colon - 1, "float") == 0) {
                    const float real = std::strtof(value->second.c_str(), nullptr);
                    std::memcpy(&bits, &real, sizeof(bits));
                } else {
                    bits = uint32_t(std::strtol(value->second.c_str(), nullptr, 10));
                }
                entries.push_back({number, uint32_t(number * sizeof(bits)), sizeof(bits)});
                numbers.push_back(bits);
            } else {
                // Its own value, but its place is kept: the numbers go in order.
                numbers.push_back(0);
            }
            names.erase(0, end + 1);
        }
        vertex = module(code.vertex, code.vertexSize);
        fragment = module(code.fragment, code.fragmentSize);
    }
    ~VulkanShader() override {
        owner.vk.vkDestroyShaderModule(owner.device.device, vertex, nullptr);
        owner.vk.vkDestroyShaderModule(owner.device.device, fragment, nullptr);
        owner.discard([&owner = owner, opaque = pipelines[0], blended = pipelines[1]] {
            owner.vk.vkDestroyPipeline(owner.device.device, opaque, nullptr);
            owner.vk.vkDestroyPipeline(owner.device.device, blended, nullptr);
        });
    }

    VkShaderModule module(const uint32_t* code, size_t size) const {
        VkShaderModuleCreateInfo info {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        info.codeSize = size;
        info.pCode = code;
        VkShaderModule made = VK_NULL_HANDLE;
        return owner.vk.vkCreateShaderModule(owner.device.device, &info, nullptr, &made) == VK_SUCCESS ? made : VK_NULL_HANDLE;
    }

    VkShaderModule vertex = VK_NULL_HANDLE, fragment = VK_NULL_HANDLE;
    std::vector<VkSpecializationMapEntry> entries;
    std::vector<uint32_t> numbers;
    /** Its corners are drawMesh's. */
    bool mesh = false;
    /** Opaque, and blended with what's there: the second is made when it's needed. */
    mutable VkPipeline pipelines[2] = {};

private:
    VulkanGraphics& owner;
};

std::unique_ptr<Shader> VulkanGraphics::createShader(const ShaderSource& source) {
    const auto found = std::find_if(std::begin(COMPILED_SHADERS), std::end(COMPILED_SHADERS), [&](const auto& each) { return source.name == each.name; });
    if (found == std::end(COMPILED_SHADERS)) {
        LOGE("No compiled shader %s: run makeshaders.py", source.name.c_str());
        return nullptr;
    }
    auto shader = std::make_unique<VulkanShader>(*this, *found, source.constants);
    if (shader->vertex == VK_NULL_HANDLE || shader->fragment == VK_NULL_HANDLE) return nullptr;
    shader->mesh = source.mesh;
    // Now, to know whether the driver takes it.
    auto& pipeline = shader->pipelines[source.mesh ? 1 : 0];
    pipeline = makePipeline(*shader, source.mesh);
    if (pipeline == VK_NULL_HANDLE) return nullptr;
    return shader;
}

VkPipeline VulkanGraphics::makePipeline(const VulkanShader& shader, bool blend) {
    VkSpecializationInfo constants {};
    constants.mapEntryCount = uint32_t(shader.entries.size());
    constants.pMapEntries = shader.entries.data();
    constants.dataSize = shader.numbers.size() * sizeof(uint32_t);
    constants.pData = shader.numbers.data();
    VkPipelineShaderStageCreateInfo stages[2] {};
    for (int i = 0; i < 2; i++) {
        stages[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[i].stage = i == 0 ? VK_SHADER_STAGE_VERTEX_BIT : VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[i].module = i == 0 ? shader.vertex : shader.fragment;
        stages[i].pName = "main";
        stages[i].pSpecializationInfo = &constants;
    }

    // The positions, then the coordinates.
    constexpr uint32_t PLACE = 2 * sizeof(float);
    const VkVertexInputBindingDescription bindings[] = {{0, PLACE, VK_VERTEX_INPUT_RATE_VERTEX}, {1, PLACE, VK_VERTEX_INPUT_RATE_VERTEX}};
    const VkVertexInputAttributeDescription attributes[] = {{0, 0, VK_FORMAT_R32G32_SFLOAT, 0}, {1, 1, VK_FORMAT_R32G32_SFLOAT, 0}};
    VkPipelineVertexInputStateCreateInfo input {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    input.vertexBindingDescriptionCount = input.vertexAttributeDescriptionCount = 2;
    input.pVertexBindingDescriptions = bindings;
    input.pVertexAttributeDescriptions = attributes;
    const VkVertexInputBindingDescription corner {0, sizeof(Corner), VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription ofCorner[] = {{0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Corner, x)}, {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Corner, u)},
                                                          {2, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(Corner, color)}};
    if (shader.mesh) {
        input.vertexBindingDescriptionCount = 1;
        input.vertexAttributeDescriptionCount = 3;
        input.pVertexBindingDescriptions = &corner;
        input.pVertexAttributeDescriptions = ofCorner;
    }
    VkPipelineInputAssemblyStateCreateInfo assembly {VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo viewport {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewport.viewportCount = viewport.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo raster {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    raster.cullMode = VK_CULL_MODE_NONE;
    raster.lineWidth = 1;
    VkPipelineMultisampleStateCreateInfo samples {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState mix {};
    mix.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    mix.blendEnable = blend;
    mix.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
    mix.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    // The window itself stays opaque.
    mix.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
    mix.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    VkPipelineColorBlendStateCreateInfo blending {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blending.attachmentCount = 1;
    blending.pAttachments = &mix;
    const VkDynamicState changing[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic {VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount = 2;
    dynamic.pDynamicStates = changing;

    VkGraphicsPipelineCreateInfo info {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    info.stageCount = 2;
    info.pStages = stages;
    info.pVertexInputState = &input;
    info.pInputAssemblyState = &assembly;
    info.pViewportState = &viewport;
    info.pRasterizationState = &raster;
    info.pMultisampleState = &samples;
    info.pColorBlendState = &blending;
    info.pDynamicState = &dynamic;
    info.layout = pipelineLayout;
    // Any of the three: they only differ in what they keep.
    info.renderPass = targetPass;
    VkPipeline made = VK_NULL_HANDLE;
    const auto result = vk.vkCreateGraphicsPipelines(device.device, VK_NULL_HANDLE, 1, &info, nullptr, &made);
    if (result != VK_SUCCESS) LOGE("Vulkan refused a shader (error %d)", int(result));
    return result == VK_SUCCESS ? made : VK_NULL_HANDLE;
}

std::unique_ptr<Picture> VulkanGraphics::createPicture(unsigned width, unsigned height, PixelFormat format, bool linear) {
    auto picture = std::make_unique<VulkanPicture>(*this, width, height, linear, false);
    if (format == PixelFormat::RGB565) picture->bytesPerPixel = 2;
    orStop([&] {
        picture->image = makeImage(width, height,
            format == PixelFormat::RGB565 ? VK_FORMAT_R5G6B5_UNORM_PACK16 : format == PixelFormat::XRGB8888 ? VK_FORMAT_B8G8R8A8_UNORM : VK_FORMAT_R8G8B8A8_UNORM,
            VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, false);
        picture->view = picture->image.view;
    });
    return picture;
}

std::unique_ptr<Picture> VulkanGraphics::createTarget(unsigned width, unsigned height, bool linear, bool mirrored) {
    auto picture = std::make_unique<VulkanPicture>(*this, width, height, linear, mirrored);
    orStop([&] {
        picture->image = makeImage(width, height, SCREEN_FORMAT,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, true);
        picture->view = picture->image.view;
        // One may be read before it's drawn on (the colors around the game mix with those before).
        const auto commands = this->commands();
        endPass();
        const VkClearColorValue nothing {};
        barrier(picture->image.image, VK_IMAGE_LAYOUT_UNDEFINED, COPIED_TO, COPYING, 0, COPYING, VK_ACCESS_TRANSFER_WRITE_BIT);
        vk.vkCmdClearColorImage(commands, picture->image.image, COPIED_TO, &nothing, 1, &WHOLE);
        barrier(picture->image.image, COPIED_TO, READ, COPYING, VK_ACCESS_TRANSFER_WRITE_BIT, READING, VK_ACCESS_SHADER_READ_BIT);
    });
    return picture;
}

// Its start and end

VulkanGraphics::VulkanGraphics(const VulkanWindow* window, const VulkanDevice::Negotiation* negotiation, bool forCore)
    : device(window, negotiation, forCore), vk(device.vk), forCore(forCore), vsync(window == nullptr || window->vsync) {
    largest = device.largestPicture;
    try {
        makeFixedParts();
        changeScreen(1, 1);
    } catch (...) {
        destroy();
        throw;
    }

    forCores.interface_type = RETRO_HW_RENDER_INTERFACE_VULKAN;
    forCores.interface_version = RETRO_HW_RENDER_INTERFACE_VULKAN_VERSION;
    forCores.handle = this;
    forCores.instance = device.instance;
    forCores.gpu = device.gpu;
    forCores.device = device.device;
    // The device's come through the instance's.
    coreshield::instanceFunction(device.instance, "vkGetDeviceProcAddr");
    forCores.get_device_proc_addr = &coreshield::deviceFunction;
    forCores.get_instance_proc_addr = &coreshield::instanceFunction;
    forCores.queue = device.queue;
    forCores.queue_index = device.queueFamily;
    forCores.set_image = [](void* self, const retro_vulkan_image* image, uint32_t count, const VkSemaphore* semaphores, uint32_t family) {
        auto& graphics = *static_cast<VulkanGraphics*>(self);
        graphics.coreImage = image != nullptr ? *image : retro_vulkan_image {};
        graphics.coreSemaphores.assign(semaphores, semaphores + (semaphores != nullptr ? count : 0));
        graphics.coreFamily = family;
    };
    forCores.get_sync_index = [](void* self) { return static_cast<VulkanGraphics*>(self)->current.load(); };
    forCores.get_sync_index_mask = [](void*) { return (1u << FRAMES) - 1; };
    forCores.set_command_buffers = [](void* self, uint32_t count, const VkCommandBuffer* buffers) {
        static_cast<VulkanGraphics*>(self)->coreCommands.assign(buffers, buffers + count);
    };
    // A frame's turn only comes once the graphics card is done with it (see nextFrame()).
    forCores.wait_sync_index = [](void*) {};
    forCores.lock_queue = [](void* self) { static_cast<VulkanGraphics*>(self)->device.queueLock.lock(); };
    forCores.unlock_queue = [](void* self) { static_cast<VulkanGraphics*>(self)->device.queueLock.unlock(); };
    forCores.set_signal_semaphore = [](void* self, VkSemaphore semaphore) { static_cast<VulkanGraphics*>(self)->coreSignal = semaphore; };
}

VulkanGraphics::~VulkanGraphics() {
    core.reset();
    freeShaders();
    destroy();
}

VkRenderPass VulkanGraphics::makePass(VkAttachmentLoadOp load, VkImageLayout before, VkImageLayout after) {
    VkAttachmentDescription color {};
    color.format = SCREEN_FORMAT;
    color.samples = VK_SAMPLE_COUNT_1_BIT;
    color.loadOp = load;
    color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    color.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    color.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    color.initialLayout = before;
    color.finalLayout = after;
    const VkAttachmentReference reference {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass {};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &reference;
    // After what was drawn or copied before, and before what comes next; the core may draw on its own
    // picture again after that.
    constexpr VkAccessFlags DRAWN = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    const VkSubpassDependency order[] = {
        {VK_SUBPASS_EXTERNAL, 0, READING | COPYING | DRAWING, READING | DRAWING, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, DRAWN | VK_ACCESS_SHADER_READ_BIT, 0},
        {0, VK_SUBPASS_EXTERNAL, READING | DRAWING, READING | COPYING | DRAWING, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT, 0},
    };
    VkRenderPassCreateInfo info {VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    info.attachmentCount = info.subpassCount = 1;
    info.pAttachments = &color;
    info.pSubpasses = &subpass;
    info.dependencyCount = 2;
    info.pDependencies = order;
    VkRenderPass made = VK_NULL_HANDLE;
    VulkanDevice::check(vk.vkCreateRenderPass(device.device, &info, nullptr, &made), "no render pass");
    return made;
}

void VulkanGraphics::makeFixedParts() {
    // Targets are always drawn whole.
    targetPass = makePass(VK_ATTACHMENT_LOAD_OP_DONT_CARE, VK_IMAGE_LAYOUT_UNDEFINED, READ);
    newScreenPass = makePass(VK_ATTACHMENT_LOAD_OP_CLEAR, VK_IMAGE_LAYOUT_UNDEFINED, COPIED_FROM);
    screenPass = makePass(VK_ATTACHMENT_LOAD_OP_LOAD, COPIED_FROM, COPIED_FROM);

    for (int linear = 0; linear < 2; linear++) {
        for (int mirrored = 0; mirrored < 2; mirrored++) {
            VkSamplerCreateInfo info {VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
            info.magFilter = info.minFilter = linear ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
            info.addressModeU = info.addressModeV = info.addressModeW =
                mirrored ? VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT : VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            VulkanDevice::check(vk.vkCreateSampler(device.device, &info, nullptr, &samplers[linear][mirrored]), "no sampler");
        }
    }

    VkDescriptorSetLayoutBinding pictures[2] {};
    for (uint32_t i = 0; i < 2; i++) {
        pictures[i].binding = i;
        pictures[i].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        pictures[i].descriptorCount = 1;
        pictures[i].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    }
    VkDescriptorSetLayoutCreateInfo set {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    set.bindingCount = 2;
    set.pBindings = pictures;
    VulkanDevice::check(vk.vkCreateDescriptorSetLayout(device.device, &set, nullptr, &setLayout), "no descriptor layout");
    const VkPushConstantRange values {VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(ShaderValues)};
    VkPipelineLayoutCreateInfo layout {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layout.setLayoutCount = layout.pushConstantRangeCount = 1;
    layout.pSetLayouts = &setLayout;
    layout.pPushConstantRanges = &values;
    VulkanDevice::check(vk.vkCreatePipelineLayout(device.device, &layout, nullptr, &pipelineLayout), "no pipeline layout");

    for (auto& each : frames) {
        VkCommandPoolCreateInfo pool {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pool.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
        pool.queueFamilyIndex = device.queueFamily;
        VulkanDevice::check(vk.vkCreateCommandPool(device.device, &pool, nullptr, &each.pool), "no command pool");
        VkCommandBufferAllocateInfo buffer {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        buffer.commandPool = each.pool;
        buffer.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        buffer.commandBufferCount = 1;
        VulkanDevice::check(vk.vkAllocateCommandBuffers(device.device, &buffer, &each.commands), "no command buffer");
        const VkFenceCreateInfo fence {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        VulkanDevice::check(vk.vkCreateFence(device.device, &fence, nullptr, &each.done), "no fence");
        const VkSemaphoreCreateInfo semaphore {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VulkanDevice::check(vk.vkCreateSemaphore(device.device, &semaphore, nullptr, &each.acquired), "no semaphore");
    }
}

void VulkanGraphics::destroy() {
    {
        const std::lock_guard<std::recursive_mutex> lock(device.queueLock);
        vk.vkDeviceWaitIdle(device.device);
    }
    freeWindowImages();
    // From the one that was next: the oldest first.
    for (uint32_t i = 1; i <= FRAMES; i++) {
        auto& each = frames[(current + i) % FRAMES];
        for (const auto& free : each.garbage) free();
        freeBuffer(each.data);
        for (const auto pool : each.setPools) vk.vkDestroyDescriptorPool(device.device, pool, nullptr);
        vk.vkDestroySemaphore(device.device, each.acquired, nullptr);
        vk.vkDestroyFence(device.device, each.done, nullptr);
        vk.vkDestroyCommandPool(device.device, each.pool, nullptr);
    }
    freeImage(screen);
    vk.vkDestroyPipelineLayout(device.device, pipelineLayout, nullptr);
    vk.vkDestroyDescriptorSetLayout(device.device, setLayout, nullptr);
    for (const auto& pair : samplers) for (const auto each : pair) vk.vkDestroySampler(device.device, each, nullptr);
    for (const auto pass : {targetPass, newScreenPass, screenPass}) vk.vkDestroyRenderPass(device.device, pass, nullptr);
}

// Memory

VulkanGraphics::Image VulkanGraphics::makeImage(unsigned width, unsigned height, VkFormat format, VkImageUsageFlags usage, bool target) {
    if (std::max(width, height) > largest) throw std::runtime_error("The graphics card has no pictures of " + std::to_string(width) + "x" + std::to_string(height));
    Image made;
    try {
        VkImageCreateInfo info {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        info.imageType = VK_IMAGE_TYPE_2D;
        info.format = format;
        info.extent = {width, height, 1};
        info.mipLevels = info.arrayLayers = 1;
        info.samples = VK_SAMPLE_COUNT_1_BIT;
        info.tiling = VK_IMAGE_TILING_OPTIMAL;
        info.usage = usage;
        VulkanDevice::check(vk.vkCreateImage(device.device, &info, nullptr, &made.image), "no picture");
        VkMemoryRequirements needs {};
        vk.vkGetImageMemoryRequirements(device.device, made.image, &needs);
        VkMemoryAllocateInfo memory {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        memory.allocationSize = needs.size;
        memory.memoryTypeIndex = device.memoryType(needs.memoryTypeBits, 0, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        VulkanDevice::check(vk.vkAllocateMemory(device.device, &memory, nullptr, &made.memory), "no memory for a picture");
        VulkanDevice::check(vk.vkBindImageMemory(device.device, made.image, made.memory, 0), "no memory for a picture");
        VkImageViewCreateInfo view {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        view.image = made.image;
        view.viewType = VK_IMAGE_VIEW_TYPE_2D;
        view.format = format;
        view.subresourceRange = WHOLE;
        VulkanDevice::check(vk.vkCreateImageView(device.device, &view, nullptr, &made.view), "no picture view");
        if (target) {
            VkFramebufferCreateInfo framebuffer {VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
            framebuffer.renderPass = targetPass;
            framebuffer.attachmentCount = 1;
            framebuffer.pAttachments = &made.view;
            framebuffer.width = width;
            framebuffer.height = height;
            framebuffer.layers = 1;
            VulkanDevice::check(vk.vkCreateFramebuffer(device.device, &framebuffer, nullptr, &made.framebuffer), "no framebuffer");
        }
    } catch (...) {
        freeImage(made);
        throw;
    }
    return made;
}

void VulkanGraphics::freeImage(const Image& image) {
    vk.vkDestroyFramebuffer(device.device, image.framebuffer, nullptr);
    vk.vkDestroyImageView(device.device, image.view, nullptr);
    vk.vkDestroyImage(device.device, image.image, nullptr);
    vk.vkFreeMemory(device.device, image.memory, nullptr);
}

VulkanGraphics::Buffer VulkanGraphics::makeBuffer(size_t size, VkBufferUsageFlags usage, VkMemoryPropertyFlags preferred) {
    Buffer made;
    try {
        made.size = size;
        VkBufferCreateInfo info {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        info.size = size;
        info.usage = usage;
        VulkanDevice::check(vk.vkCreateBuffer(device.device, &info, nullptr, &made.buffer), "no buffer");
        VkMemoryRequirements needs {};
        vk.vkGetBufferMemoryRequirements(device.device, made.buffer, &needs);
        VkMemoryAllocateInfo memory {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        memory.allocationSize = needs.size;
        memory.memoryTypeIndex = device.memoryType(needs.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, preferred);
        VulkanDevice::check(vk.vkAllocateMemory(device.device, &memory, nullptr, &made.memory), "no memory for a buffer");
        VulkanDevice::check(vk.vkBindBufferMemory(device.device, made.buffer, made.memory, 0), "no memory for a buffer");
        void* bytes = nullptr;
        VulkanDevice::check(vk.vkMapMemory(device.device, made.memory, 0, VK_WHOLE_SIZE, 0, &bytes), "no way into a buffer");
        made.bytes = static_cast<uint8_t*>(bytes);
    } catch (...) {
        freeBuffer(made);
        throw;
    }
    return made;
}

void VulkanGraphics::freeBuffer(const Buffer& buffer) {
    vk.vkDestroyBuffer(device.device, buffer.buffer, nullptr);
    vk.vkFreeMemory(device.device, buffer.memory, nullptr);
}

std::pair<uint8_t*, VkDeviceSize> VulkanGraphics::room(size_t size) {
    auto& now = frame();
    if (now.dataUsed + size > now.data.size) {
        // What's already in the old one is still needed.
        auto bigger = makeBuffer(std::max({now.data.size * 2, size, size_t(1) << 16}), VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT, 0);
        discard([this, old = now.data] { freeBuffer(old); });
        now.data = bigger;
        now.dataUsed = 0;
    }
    const auto offset = now.dataUsed;
    now.dataUsed += (size + 15) / 16 * 16;
    return {now.data.bytes + offset, offset};
}

void VulkanGraphics::discard(std::function<void()> free) { frame().garbage.push_back(std::move(free)); }

// Drawing

VkCommandBuffer VulkanGraphics::commands() {
    if (!recording) {
        VkCommandBufferBeginInfo info {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        VulkanDevice::check(vk.vkBeginCommandBuffer(frame().commands, &info), "no commands");
        recording = true;
    }
    return frame().commands;
}

void VulkanGraphics::barrier(VkImage image, VkImageLayout before, VkImageLayout after, VkPipelineStageFlags from, VkAccessFlags written,
                             VkPipelineStageFlags to, VkAccessFlags used) {
    VkImageMemoryBarrier info {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    info.srcAccessMask = written;
    info.dstAccessMask = used;
    info.oldLayout = before;
    info.newLayout = after;
    info.srcQueueFamilyIndex = info.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    info.image = image;
    info.subresourceRange = WHOLE;
    vk.vkCmdPipelineBarrier(commands(), from, to, 0, 0, nullptr, 0, nullptr, 1, &info);
}

void VulkanGraphics::setScreenSize(unsigned width, unsigned height) {
    if (!isBroken()) orStop([&] { changeScreen(width, height); });
}

void VulkanGraphics::changeScreen(unsigned width, unsigned height) {
    width = std::max(width, 1u);
    height = std::max(height, 1u);
    if (width == screenWidth && height == screenHeight) return;
    endPass();
    const auto made = makeImage(width, height, SCREEN_FORMAT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, true);
    discard([this, old = screen] { freeImage(old); });
    screen = made;
    screenWidth = width;
    screenHeight = height;
    screenIsNew = windowChanged = true;
    madeAgain = false;
}

void VulkanGraphics::startPass(VkRenderPass pass, VkFramebuffer on, unsigned width, unsigned height) {
    const auto commands = this->commands();
    endPass();
    const VkClearValue black {{{0, 0, 0, 1}}};
    VkRenderPassBeginInfo info {VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    info.renderPass = pass;
    info.framebuffer = on;
    info.renderArea.extent = {width, height};
    info.clearValueCount = 1;
    info.pClearValues = &black;
    vk.vkCmdBeginRenderPass(commands, &info, VK_SUBPASS_CONTENTS_INLINE);
    vk.vkCmdSetScissor(commands, 0, 1, &info.renderArea);
    drawingOn = on;
}

/** What is drawn on it one after another goes together. */
void VulkanGraphics::startScreenPass() {
    if (drawingOn == screen.framebuffer && !screenIsNew) return;
    startPass(screenIsNew ? newScreenPass : screenPass, screen.framebuffer, screenWidth, screenHeight);
    screenIsNew = false;
}

void VulkanGraphics::endPass() {
    if (drawingOn == VK_NULL_HANDLE) return;
    vk.vkCmdEndRenderPass(frame().commands);
    drawingOn = VK_NULL_HANDLE;
}

void VulkanGraphics::draw(const Draw& draw) {
    if (!isBroken()) orStop([&] { drawNow(draw); });
}

void VulkanGraphics::drawNow(const Draw& draw) {
    const auto& shader = static_cast<const VulkanShader&>(*draw.shader);
    const auto* picture = static_cast<const VulkanPicture*>(draw.picture);
    const auto* previous = draw.previous != nullptr ? static_cast<const VulkanPicture*>(draw.previous) : picture;
    const auto* target = static_cast<const VulkanPicture*>(draw.target);
    if (picture->view == VK_NULL_HANDLE) return;
    auto& pipeline = shader.pipelines[draw.blend ? 1 : 0];
    if (pipeline == VK_NULL_HANDLE) pipeline = makePipeline(shader, draw.blend);
    if (pipeline == VK_NULL_HANDLE) return;

    // The corners. Vulkan's -1 is the first row, on the screen the top one.
    constexpr size_t SIZE = 12 * sizeof(float);
    const auto [bytes, offset] = room(2 * SIZE);
    auto* places = reinterpret_cast<float*>(bytes);
    std::memcpy(places, draw.vertices, SIZE);
    std::memcpy(places + 12, draw.coordinates, SIZE);
    if (target == nullptr) for (int i = 1; i < 12; i += 2) places[i] = -places[i];

    auto& now = frame();
    const auto commands = this->commands();
    if (target != nullptr) startPass(targetPass, target->image.framebuffer, target->width, target->height);
    else startScreenPass();
    VkViewport viewport {0, 0, 0, 0, 0, 1};
    if (target != nullptr) {
        viewport.width = float(target->width);
        viewport.height = float(target->height);
    } else {
        viewport.x = float(draw.area.x);
        viewport.y = float(int(screenHeight) - draw.area.y - int(draw.area.height));
        viewport.width = float(draw.area.width);
        viewport.height = float(draw.area.height);
    }
    if (viewport.width <= 0 || viewport.height <= 0) return;
    vk.vkCmdSetViewport(commands, 0, 1, &viewport);
    vk.vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);

    bind(*picture, *previous, draw.values);
    const VkBuffer buffers[] = {now.data.buffer, now.data.buffer};
    const VkDeviceSize offsets[] = {offset, offset + SIZE};
    vk.vkCmdBindVertexBuffers(commands, 0, 2, buffers, offsets);
    vk.vkCmdDraw(commands, 6, 1, 0, 0);
}

void VulkanGraphics::bind(const VulkanPicture& picture, const VulkanPicture& previous, const ShaderValues& values) {
    auto& now = frame();
    const auto commands = this->commands();
    if (now.setsUsed == now.setPools.size() * SETS_PER_POOL) {
        const VkDescriptorPoolSize size {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2 * SETS_PER_POOL};
        VkDescriptorPoolCreateInfo info {VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        info.maxSets = SETS_PER_POOL;
        info.poolSizeCount = 1;
        info.pPoolSizes = &size;
        VkDescriptorPool pool = VK_NULL_HANDLE;
        VulkanDevice::check(vk.vkCreateDescriptorPool(device.device, &info, nullptr, &pool), "no descriptor pool");
        now.setPools.push_back(pool);
    }
    VkDescriptorSetAllocateInfo allocation {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    allocation.descriptorPool = now.setPools[now.setsUsed / SETS_PER_POOL];
    allocation.descriptorSetCount = 1;
    allocation.pSetLayouts = &setLayout;
    VkDescriptorSet set = VK_NULL_HANDLE;
    VulkanDevice::check(vk.vkAllocateDescriptorSets(device.device, &allocation, &set), "no descriptor set");
    now.setsUsed++;
    const auto described = [this](const VulkanPicture& each) { return VkDescriptorImageInfo {samplers[each.linear][each.mirrored], each.view, each.layout}; };
    const VkDescriptorImageInfo pictures[] = {described(picture), described(previous)};
    VkWriteDescriptorSet write {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = set;
    write.descriptorCount = 2;
    write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    write.pImageInfo = pictures;
    vk.vkUpdateDescriptorSets(device.device, 1, &write, 0, nullptr);
    vk.vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout, 0, 1, &set, 0, nullptr);
    vk.vkCmdPushConstants(commands, pipelineLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(values), &values);
}

void VulkanGraphics::drawParts(const Shader& shader, const ShaderValues& values, const Mesh& mesh, const MeshPart* parts, size_t count) {
    if (!isBroken()) orStop([&] { drawPartsNow(static_cast<const VulkanShader&>(shader), values, mesh, parts, count); });
}

void VulkanGraphics::drawPartsNow(const VulkanShader& shader, const ShaderValues& values, const Mesh& mesh, const MeshPart* parts, size_t count) {
    // Together: more room may be in another buffer.
    const size_t cornersSize = mesh.cornerCount * sizeof(Corner), indicesSize = mesh.indexCount * sizeof(uint16_t);
    const auto [bytes, offset] = room(cornersSize + indicesSize);
    // Vulkan's -1 is the top. Only written: reading this memory back can be slow.
    auto* corners = reinterpret_cast<Corner*>(bytes);
    for (size_t i = 0; i < mesh.cornerCount; i++) {
        const auto& each = mesh.corners[i];
        corners[i] = {each.x, float(screenHeight) - each.y, each.u, each.v, each.color};
    }
    std::memcpy(bytes + cornersSize, mesh.indices, indicesSize);
    const auto buffer = frame().data.buffer;

    const auto commands = this->commands();
    startScreenPass();
    const VkViewport viewport {0, 0, float(screenWidth), float(screenHeight), 0, 1};
    vk.vkCmdSetViewport(commands, 0, 1, &viewport);
    vk.vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS, shader.pipelines[1]);
    vk.vkCmdBindVertexBuffers(commands, 0, 1, &buffer, &offset);
    vk.vkCmdBindIndexBuffer(commands, buffer, offset + cornersSize, VK_INDEX_TYPE_UINT16);
    const VulkanPicture* bound = nullptr;
    for (size_t i = 0; i < count; i++) {
        const auto& part = parts[i];
        const auto* picture = static_cast<const VulkanPicture*>(part.picture);
        if (picture->view == VK_NULL_HANDLE) continue;
        if (std::exchange(bound, picture) != picture) bind(*picture, *picture, values);
        // It can't start before the screen.
        const int right = part.inside.x + int(part.inside.width), bottom = int(screenHeight) - part.inside.y;
        const int left = std::max(part.inside.x, 0), top = std::max(bottom - int(part.inside.height), 0);
        if (right <= left || bottom <= top) continue;
        const VkRect2D inside {{left, top}, {uint32_t(right - left), uint32_t(bottom - top)}};
        vk.vkCmdSetScissor(commands, 0, 1, &inside);
        vk.vkCmdDrawIndexed(commands, part.indexCount, 1, part.firstIndex, 0, 0);
    }
    // startScreenPass() sets it once for the whole pass.
    const VkRect2D whole {{0, 0}, {screenWidth, screenHeight}};
    vk.vkCmdSetScissor(commands, 0, 1, &whole);
}

void VulkanGraphics::readScreen(const Area& area, uint8_t* pixels) {
    // Black, if it can't.
    std::memset(pixels, 0, size_t(area.width) * area.height * 4);
    if (!isBroken()) orStop([&] { read(area, pixels); });
}

void VulkanGraphics::read(const Area& area, uint8_t* pixels) {
    const size_t size = size_t(area.width) * area.height * 4;
    const auto copy = makeBuffer(size, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
    discard([this, copy] { freeBuffer(copy); });
    // In case nothing was drawn on it.
    startScreenPass();
    endPass();
    VkBufferImageCopy what {};
    what.imageSubresource = WHOLE_LAYER;
    what.imageOffset = {area.x, int(screenHeight) - area.y - int(area.height), 0};
    what.imageExtent = {area.width, area.height, 1};
    vk.vkCmdCopyImageToBuffer(commands(), screen.image, COPIED_FROM, copy.buffer, 1, &what);
    VkMemoryBarrier readable {VK_STRUCTURE_TYPE_MEMORY_BARRIER};
    readable.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    readable.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    vk.vkCmdPipelineBarrier(commands(), COPYING, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &readable, 0, nullptr, 0, nullptr);
    submit();
    if (!broken) {
        const auto result = vk.vkWaitForFences(device.device, 1, &frame().done, VK_TRUE, UINT64_MAX);
        if (result == VK_SUCCESS) std::memcpy(pixels, copy.bytes, size);
        else stopWorking(result);
    }
    nextFrame();
}

void VulkanGraphics::submit(const WindowImage* shown) {
    commands();
    endPass();
    auto& now = frame();
    if (!borrowed.empty()) {
        for (auto& each : borrowed) {
            std::swap(each.srcQueueFamilyIndex, each.dstQueueFamilyIndex);
            each.srcAccessMask = each.dstAccessMask = 0;
        }
        vk.vkCmdPipelineBarrier(now.commands, READING, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, uint32_t(borrowed.size()), borrowed.data());
        borrowed.clear();
    }
    auto result = vk.vkEndCommandBuffer(now.commands);
    recording = false;

    std::vector<VkPipelineStageFlags> stages(waits.size(), READING);
    std::vector<VkSemaphore> signals;
    if (shown != nullptr) {
        // This frame's old one is free again: the graphics card is done with the frame that waited for it.
        std::swap(now.acquired, windowImageReady);
        waits.push_back(now.acquired);
        stages.push_back(COPYING);
        signals.push_back(shown->drawn);
    }
    if (signal != VK_NULL_HANDLE) signals.push_back(signal);
    VkSubmitInfo work[2] {};
    work[0].sType = work[1].sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    work[0].commandBufferCount = uint32_t(commandsBefore.size());
    work[0].pCommandBuffers = commandsBefore.data();
    work[1].commandBufferCount = 1;
    work[1].pCommandBuffers = &now.commands;
    work[1].waitSemaphoreCount = uint32_t(waits.size());
    work[1].pWaitSemaphores = waits.data();
    work[1].pWaitDstStageMask = stages.data();
    work[1].signalSemaphoreCount = uint32_t(signals.size());
    work[1].pSignalSemaphores = signals.data();
    const int first = commandsBefore.empty() ? 1 : 0;
    // Once broken, the frames that the core still runs only go through the motions.
    if (!broken) {
        if (result == VK_SUCCESS) {
            const std::lock_guard<std::recursive_mutex> lock(device.queueLock);
            result = vk.vkQueueSubmit(device.queue, uint32_t(2 - first), work + first, now.done);
        }
        if (result != VK_SUCCESS) stopWorking(result);
        now.submitted = result == VK_SUCCESS;
    }
    waits.clear();
    commandsBefore.clear();
    signal = VK_NULL_HANDLE;
}

void VulkanGraphics::stopWorking(VkResult result) {
    LOGE("Vulkan stopped working (error %d)", int(result));
    broken = true;
    coreshield::crash();
}

void VulkanGraphics::nextFrame() {
    current = (current + 1) % FRAMES;
    coreRan = false;
    auto& next = frame();
    if (next.submitted) {
        auto result = vk.vkWaitForFences(device.device, 1, &next.done, VK_TRUE, UINT64_MAX);
        if (result == VK_SUCCESS) result = vk.vkResetFences(device.device, 1, &next.done);
        if (result != VK_SUCCESS && !broken) stopWorking(result);
        next.submitted = false;
    }
    vk.vkResetCommandPool(device.device, next.pool, 0);
    for (const auto pool : next.setPools) vk.vkResetDescriptorPool(device.device, pool, 0);
    next.setsUsed = next.dataUsed = 0;
    for (const auto& free : next.garbage) free();
    next.garbage.clear();
}

// The window

void VulkanGraphics::freeWindowImages() {
    // It may have been told about a picture that nothing drew on: it can't be used for another.
    if (windowImageReady != VK_NULL_HANDLE) vk.vkDestroySemaphore(device.device, windowImageReady, nullptr);
    windowImageReady = VK_NULL_HANDLE;
    windowImage.reset();
    for (const auto& each : windowImageList) vk.vkDestroySemaphore(device.device, each.drawn, nullptr);
    windowImageList.clear();
    if (windowImages != VK_NULL_HANDLE) vk.vkDestroySwapchainKHR(device.device, windowImages, nullptr);
    windowImages = VK_NULL_HANDLE;
}

/** None while the window has no size (minimized). */
void VulkanGraphics::makeWindowImages() {
    {
        const std::lock_guard<std::recursive_mutex> lock(device.queueLock);
        vk.vkDeviceWaitIdle(device.device);
    }
    freeWindowImages();
    VkSurfaceCapabilitiesKHR can {};
    auto result = vk.vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device.gpu, device.surface, &can);
    if (surfaceLost || result == VK_ERROR_SURFACE_LOST_KHR) {
        // As PCSX2: some drivers take it away when the screen changes.
        surfaceLost = false;
        if (device.windowComesBack()) return device.dropSurface();
        device.remakeSurface();
        result = vk.vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device.gpu, device.surface, &can);
    }
    VulkanDevice::check(result, "the window is gone");
    windowSize = can.currentExtent;
    if (windowSize.width == UINT32_MAX) {
        windowSize.width = std::clamp(screenWidth, can.minImageExtent.width, can.maxImageExtent.width);
        windowSize.height = std::clamp(screenHeight, can.minImageExtent.height, can.maxImageExtent.height);
    }
    if (windowSize.width == 0 || windowSize.height == 0) return;

    uint32_t count = 0;
    vk.vkGetPhysicalDeviceSurfaceFormatsKHR(device.gpu, device.surface, &count, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(count);
    vk.vkGetPhysicalDeviceSurfaceFormatsKHR(device.gpu, device.surface, &count, formats.data());
    if (formats.empty()) throw std::runtime_error("Vulkan can't draw on the window");
    // Colors as they are, as with OpenGL.
    auto format = formats.front();
    // Any will do.
    if (format.format == VK_FORMAT_UNDEFINED) format.format = VK_FORMAT_B8G8R8A8_UNORM;
    for (const auto& each : formats) {
        const bool plain = each.format == VK_FORMAT_B8G8R8A8_UNORM || each.format == VK_FORMAT_R8G8B8A8_UNORM;
        if (plain && each.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            format = each;
            break;
        }
    }
    auto mode = VK_PRESENT_MODE_FIFO_KHR;
    if (!vsync) {
        vk.vkGetPhysicalDeviceSurfacePresentModesKHR(device.gpu, device.surface, &count, nullptr);
        std::vector<VkPresentModeKHR> modes(count);
        vk.vkGetPhysicalDeviceSurfacePresentModesKHR(device.gpu, device.surface, &count, modes.data());
        for (const auto each : {VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR}) {
            if (std::find(modes.begin(), modes.end(), each) != modes.end()) mode = each;
        }
    }

    VkSwapchainCreateInfoKHR info {VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    info.surface = device.surface;
    // One more than the driver keeps, as RetroArch and Eden: a late frame doesn't halve the frame rate.
    // Where nothing tells when a picture is shown, no more than three: their number is what keeps the delay low.
    waitsForShown = device.tellsWhenShown && mode == VK_PRESENT_MODE_FIFO_KHR;
    info.minImageCount = std::max(can.minImageCount + (waitsForShown ? 1 : 0), 3u);
    if (can.maxImageCount > 0) info.minImageCount = std::min(info.minImageCount, can.maxImageCount);
    info.imageFormat = format.format;
    info.imageColorSpace = format.colorSpace;
    info.imageExtent = windowSize;
    info.imageArrayLayers = 1;
    info.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    // As it's drawn: a phone on its side is turned by the system.
    info.preTransform = (can.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR) != 0 ? VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR : can.currentTransform;
    // There's always one; our pictures are opaque for all of them.
    for (const auto each : {VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR, VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
                            VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR}) {
        info.compositeAlpha = each;
        if ((can.supportedCompositeAlpha & each) != 0) break;
    }
    info.presentMode = mode;
    info.clipped = VK_TRUE;
    if (device.takesImagesInfo) info.pNext = device.imagesInfo();
    result = vk.vkCreateSwapchainKHR(device.device, &info, nullptr, &windowImages);
    if (result == VK_ERROR_SURFACE_LOST_KHR && device.windowComesBack()) return device.dropSurface();
    VulkanDevice::check(result, "can't draw on the window");
    vk.vkGetSwapchainImagesKHR(device.device, windowImages, &count, nullptr);
    std::vector<VkImage> images(count);
    vk.vkGetSwapchainImagesKHR(device.device, windowImages, &count, images.data());
    const VkSemaphoreCreateInfo semaphore {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VulkanDevice::check(vk.vkCreateSemaphore(device.device, &semaphore, nullptr, &windowImageReady), "no semaphore");
    shown = 0;
    for (const auto image : images) {
        WindowImage each {image};
        VulkanDevice::check(vk.vkCreateSemaphore(device.device, &semaphore, nullptr, &each.drawn), "no semaphore");
        windowImageList.push_back(each);
    }
    windowChanged = false;
}

void VulkanGraphics::takeWindowImage() {
    // Twice: the window's size may have just changed.
    for (int tries = 0; tries < 2 && !windowImage && device.surface != VK_NULL_HANDLE; tries++) {
        if (windowChanged || windowImages == VK_NULL_HANDLE) makeWindowImages();
        if (windowImages == VK_NULL_HANDLE) return;
        // Not forever: a hidden window may never be shown again. The game goes on at about its speed.
        const uint64_t WAIT = hidden ? 16'000'000 : 100'000'000;
        uint32_t index = 0;
        const auto result = vk.vkAcquireNextImageKHR(device.device, windowImages, WAIT, windowImageReady, VK_NULL_HANDLE, &index);
        if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR) windowImage = index;
        // Seen again: new ones, to wait for the screen as before (see waitForScreen()).
        if (windowImage && hidden && vsync && device.tellsWhenShown && !waitsForShown) windowChanged = true;
        hidden = result == VK_TIMEOUT;
        surfaceLost = result == VK_ERROR_SURFACE_LOST_KHR;
        if (result == VK_ERROR_DEVICE_LOST) stopWorking(result);
        if (result != VK_ERROR_OUT_OF_DATE_KHR && !surfaceLost) return;
        windowChanged = true;
    }
}

void VulkanGraphics::waitForScreen() {
    if (!waitsForShown || shown < 2 || windowChanged) return;
    constexpr uint64_t WAIT = 100'000'000;
    const auto result = vk.vkWaitForPresentKHR(device.device, windowImages, shown - 1, WAIT);
    // Nobody sees the window, or the driver doesn't tell: the wait for its next picture has to do.
    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) waitsForShown = false;
}

void VulkanGraphics::present() {
    if (!isBroken()) orStop([this] { show(); });
}

void VulkanGraphics::setVsync(bool on) {
    if (std::exchange(vsync, on) != on) windowChanged = true;
}

void VulkanGraphics::setWindow(bool there) {
    if (there == (device.surface != VK_NULL_HANDLE)) return;
    orStop([&] {
        if (!there) {
            {
                const std::lock_guard<std::recursive_mutex> lock(device.queueLock);
                vk.vkDeviceWaitIdle(device.device);
            }
            freeWindowImages();
            device.dropSurface();
        } else device.remakeSurface();
        windowChanged = true;
        surfaceLost = hidden = false;
    });
}

void VulkanGraphics::show() {
    if (windowChanged || !windowImage) {
        // Of the old size, if there is one.
        windowImage.reset();
        takeWindowImage();
    }
    if (broken) return;
    if (!windowImage) {
        if (recording) {
            submit();
            nextFrame();
        }
        return;
    }

    // In case nothing was drawn on it.
    startScreenPass();
    endPass();
    const auto index = *windowImage;
    const auto& image = windowImageList[index];
    barrier(image.image, VK_IMAGE_LAYOUT_UNDEFINED, COPIED_TO, COPYING, 0, COPYING, VK_ACCESS_TRANSFER_WRITE_BIT);
    VkImageBlit blit {};
    blit.srcSubresource = blit.dstSubresource = WHOLE_LAYER;
    blit.srcOffsets[1] = {int(screenWidth), int(screenHeight), 1};
    blit.dstOffsets[1] = {int(windowSize.width), int(windowSize.height), 1};
    const bool same = windowSize.width == screenWidth && windowSize.height == screenHeight;
    vk.vkCmdBlitImage(commands(), screen.image, COPIED_FROM, image.image, COPIED_TO, 1, &blit, same ? VK_FILTER_NEAREST : VK_FILTER_LINEAR);
    barrier(image.image, COPIED_TO, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, COPYING, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0);
    submit(&image);
    windowImage.reset();
    if (broken) return;
    VkPresentInfoKHR info {VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    info.waitSemaphoreCount = info.swapchainCount = 1;
    info.pWaitSemaphores = &image.drawn;
    info.pSwapchains = &windowImages;
    info.pImageIndices = &index;
    shown++;
    VkPresentIdKHR id {VK_STRUCTURE_TYPE_PRESENT_ID_KHR, nullptr, 1, &shown};
    if (waitsForShown) info.pNext = &id;
    {
        const std::lock_guard<std::recursive_mutex> lock(device.queueLock);
        const auto result = vk.vkQueuePresentKHR(device.queue, &info);
        if (result == VK_SUBOPTIMAL_KHR) windowChanged = !std::exchange(madeAgain, true);
        else if (result != VK_SUCCESS) windowChanged = true;
        surfaceLost = result == VK_ERROR_SURFACE_LOST_KHR;
        if (result == VK_ERROR_DEVICE_LOST) stopWorking(result);
    }
    nextFrame();
    if (!vsync || broken) return;
    // The waits for the screen are here, before the next frame reads its input: with them after it, pictures
    // would pile up, each showing what was pressed long before.
    waitForScreen();
    if (!windowChanged) takeWindowImage();
}

// Cores that draw with Vulkan

const retro_hw_render_interface* VulkanGraphics::coreInterface() { return reinterpret_cast<const retro_hw_render_interface*>(&forCores); }

void VulkanGraphics::startCoreFrame() {
    orStop([this] {
        // Its last frame ends here if it wasn't shown: what came with it is used, once (semaphores), and what
        // the core gave to the graphics card itself is done when this frame's turn comes back.
        if (recording || coreRan) {
            submit();
            nextFrame();
        }
        coreRan = forCore;
    });
}

void VulkanGraphics::skipCorePicture() { orStop([this] { takeCoreFrame(); }); }

void VulkanGraphics::takeCoreFrame() {
    commandsBefore.insert(commandsBefore.end(), coreCommands.begin(), coreCommands.end());
    // Its commands are in the same queue as ours: they come first, no semaphore is needed.
    const bool wait = coreCommands.empty() && !coreSemaphores.empty();
    coreCommands.clear();
    if (wait) {
        waits.insert(waits.end(), coreSemaphores.begin(), coreSemaphores.end());
        if (coreFamily != VK_QUEUE_FAMILY_IGNORED && coreFamily != device.queueFamily) {
            endPass();
            VkImageMemoryBarrier take {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            take.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            take.oldLayout = take.newLayout = coreImage.image_layout;
            take.srcQueueFamilyIndex = coreFamily;
            take.dstQueueFamilyIndex = device.queueFamily;
            take.image = coreImage.create_info.image;
            take.subresourceRange = coreImage.create_info.subresourceRange;
            vk.vkCmdPipelineBarrier(commands(), READING, READING, 0, 0, nullptr, 0, nullptr, 1, &take);
            borrowed.push_back(take);
        }
    }
    coreSemaphores.clear();
    signal = coreSignal;
    coreSignal = VK_NULL_HANDLE;
}

Picture* VulkanGraphics::corePicture(unsigned width, unsigned height) {
    orStop([this] { takeCoreFrame(); });
    if (coreImage.image_view == VK_NULL_HANDLE || width == 0 || height == 0) return core.get();
    if (!core || core->width != width || core->height != height) core = std::make_unique<VulkanPicture>(*this, width, height, core && core->linear, false);
    core->view = coreImage.image_view;
    core->layout = coreImage.image_layout;
    return core.get();
}

} // namespace libretrodroid
