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

#ifndef LIBRETRODROID_VULKANGRAPHICS_H
#define LIBRETRODROID_VULKANGRAPHICS_H

#include <array>
#include <atomic>
#include <functional>
#include <optional>
#include <vector>

#include "../graphics.h"
#include "coreshield.h"
#include "vulkandevice.h"

namespace libretrodroid {

/**
 * Vulkan. The screen is a picture of ours, copied to the window when it's shown: so it can be read, and
 * drawn on again.
 */
class VulkanGraphics : public Graphics {
public:
    /** [window] may be null (nothing is shown), and so may [negotiation]. [forCore]: it draws with Vulkan too. */
    VulkanGraphics(const VulkanWindow* window, const VulkanDevice::Negotiation* negotiation, bool forCore);
    ~VulkanGraphics() override;

    std::unique_ptr<Picture> createPicture(unsigned width, unsigned height, PixelFormat format, bool linear) override;
    std::unique_ptr<Picture> createTarget(unsigned width, unsigned height, bool linear, bool mirrored) override;
    std::unique_ptr<Shader> createShader(const ShaderSource& source) override;

    void setScreenSize(unsigned width, unsigned height) override;
    void clearScreen() override { screenIsNew = true; }
    void draw(const Draw& draw) override;
    void readScreen(const Area& area, uint8_t* pixels) override;
    void present() override;
    void skipPresent() override;
    void setWindow(bool there) override;
    /** As VulkanWindow::vsync, which it starts with. */
    void setVsync(bool on) override;
    bool isBroken() const override { return broken || coreshield::crashed(); }

    void setCoreScreen(unsigned, unsigned, bool, bool) override {}
    Picture* corePicture(unsigned width, unsigned height) override;
    void skipCorePicture() override;
    const retro_hw_render_interface* coreInterface() override;
    void startCoreFrame() override;

protected:
    void drawParts(const Shader& shader, const ShaderValues& values, const Mesh& mesh, const MeshPart* parts, size_t count) override;

private:
    class VulkanPicture;
    class VulkanShader;

    struct Buffer {
        VkBuffer buffer = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        uint8_t* bytes = nullptr;
        size_t size = 0;
    };

    /** What one frame uses, until the graphics card is done with it. */
    struct Frame {
        VkCommandPool pool = VK_NULL_HANDLE;
        VkCommandBuffer commands = VK_NULL_HANDLE;
        VkFence done = VK_NULL_HANDLE;
        VkSemaphore acquired = VK_NULL_HANDLE;
        bool submitted = false;
        std::vector<VkDescriptorPool> setPools;
        size_t setsUsed = 0;
        /** Corners and pixels on their way to the graphics card. */
        Buffer data;
        size_t dataUsed = 0;
        std::vector<std::function<void()>> garbage;
    };

    struct Image {
        VkImage image = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        VkImageView view = VK_NULL_HANDLE;
        VkFramebuffer framebuffer = VK_NULL_HANDLE;
    };

    struct WindowImage {
        VkImage image = VK_NULL_HANDLE;
        VkSemaphore drawn = VK_NULL_HANDLE;
    };

    void makeFixedParts();
    VkRenderPass makePass(VkAttachmentLoadOp load, VkImageLayout before, VkImageLayout after);
    void destroy();

    Image makeImage(unsigned width, unsigned height, VkFormat format, VkImageUsageFlags usage, bool target);
    void freeImage(const Image& image);
    Buffer makeBuffer(size_t size, VkBufferUsageFlags usage, VkMemoryPropertyFlags preferred);
    void freeBuffer(const Buffer& buffer);
    VkPipeline makePipeline(const VulkanShader& shader, bool blend);

    Frame& frame() { return frames[current]; }
    /** The current frame's, ready for more. */
    VkCommandBuffer commands();
    /** Room in the current frame's data. */
    std::pair<uint8_t*, VkDeviceSize> room(size_t size);
    /** [free] runs once the graphics card is done with all it has been given. */
    void discard(std::function<void()> free);
    void startPass(VkRenderPass pass, VkFramebuffer on, unsigned width, unsigned height);
    void startScreenPass();
    void endPass();
    void barrier(VkImage image, VkImageLayout before, VkImageLayout after, VkPipelineStageFlags from, VkAccessFlags written,
                 VkPipelineStageFlags to, VkAccessFlags used);
    /** Gives the current frame to the graphics card. [shown]: the window's picture it draws. */
    void submit(const WindowImage* shown = nullptr);
    /** The next frame's turn, once the graphics card is done with it. */
    void nextFrame();
    /** The driver gave up. Not an exception: it may be inside the core's own calls. */
    void stopWorking(VkResult result);
    /** Does [work]; its problems (no memory left...) stop the drawing instead of going on into the core's own calls. */
    template<typename Work>
    void orStop(Work work);
    void changeScreen(unsigned width, unsigned height);
    void drawNow(const Draw& draw);
    void drawPartsNow(const VulkanShader& shader, const ShaderValues& values, const Mesh& mesh, const MeshPart* parts, size_t count);
    /** What the next drawing reads: two pictures and the shader's values. */
    void bind(const VulkanPicture& picture, const VulkanPicture& previous, const ShaderValues& values);
    void read(const Area& area, uint8_t* pixels);
    void show();

    /** What came with the core's picture: used once, also if it isn't shown. */
    void takeCoreFrame();
    void makeWindowImages();
    void freeWindowImages();
    /** The window's next picture: waits while they are all on their way to the screen. */
    void takeWindowImage();
    /** Until the picture before the last one is on the screen. */
    void waitForScreen();

    VulkanDevice device;
    const VulkanFunctions& vk;
    const bool forCore;
    bool vsync;
    std::atomic<bool> broken { false };

    VkDescriptorSetLayout setLayout = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
    /** Pixelated or smooth; past the edges the last pixel or mirrored. */
    VkSampler samplers[2][2] = {};
    VkRenderPass targetPass = VK_NULL_HANDLE, newScreenPass = VK_NULL_HANDLE, screenPass = VK_NULL_HANDLE;

    static constexpr uint32_t FRAMES = 2;
    std::array<Frame, FRAMES> frames;
    std::atomic<uint32_t> current { 0 };
    bool recording = false;
    /** The core ran in this frame's turn. */
    bool coreRan = false;
    VkFramebuffer drawingOn = VK_NULL_HANDLE;

    Image screen;
    bool screenIsNew = true;

    VkSwapchainKHR windowImages = VK_NULL_HANDLE;
    std::vector<WindowImage> windowImageList;
    VkExtent2D windowSize {};
    bool windowChanged = true, surfaceLost = false;
    /** The driver would like others, and got them once for this size: some never stop asking. */
    bool madeAgain = false;
    /** The window gives no pictures: nobody sees it. */
    bool hidden = false;
    /** The one to draw on next, there once the semaphore says so. */
    std::optional<uint32_t> windowImage;
    VkSemaphore windowImageReady = VK_NULL_HANDLE;
    /** Pictures given to the window since its were made, and whether the driver tells when each is seen. */
    uint64_t shown = 0;
    bool waitsForShown = false;
    /** After one that took too long: how many more must be on time before it waits for them again. */
    uint32_t untilWait = 0;

    // Of a core that draws with Vulkan: what it gave with its last picture.
    retro_hw_render_interface_vulkan forCores {};
    std::unique_ptr<VulkanPicture> core;
    retro_vulkan_image coreImage {};
    uint32_t coreFamily = VK_QUEUE_FAMILY_IGNORED;
    std::vector<VkSemaphore> coreSemaphores, waits;
    std::vector<VkCommandBuffer> coreCommands, commandsBefore;
    VkSemaphore coreSignal = VK_NULL_HANDLE, signal = VK_NULL_HANDLE;
    /** To give back to the core's queue when the frame ends. */
    std::vector<VkImageMemoryBarrier> borrowed;
};

} // namespace libretrodroid

#endif // LIBRETRODROID_VULKANGRAPHICS_H
