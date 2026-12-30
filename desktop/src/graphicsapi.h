// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <memory>
#include <string>
#include <vector>

namespace libretrodroid {
struct VulkanWindow;
struct Direct3DWindow;
}

namespace app {

/** The graphics card, for all but OpenGL. */
struct CardChoice {
    /** Empty: the fastest one. */
    std::string name;
    /** The integrated one instead of the fastest. */
    bool savesPower = false;
    bool operator==(const CardChoice&) const = default;
};
/** For the one in the settings: Automatic (empty) saves power while the computer runs on its battery. */
CardChoice cardChoice(const std::string& chosen);

/** For Vulkan to draw on a window: its number in the system. */
std::shared_ptr<const libretrodroid::VulkanWindow> vulkanWindow(unsigned long long id, bool vsync, const CardChoice& card);

/** What games are drawn with, as the user chose. In the settings' order. */
enum class GraphicsApi { Automatic, OpenGL, Vulkan, Direct3D11, Direct3D12 };
constexpr bool isDirect3D(GraphicsApi api) { return api == GraphicsApi::Direct3D11 || api == GraphicsApi::Direct3D12; }
const char* nameOf(GraphicsApi api);
/** Whether this system can have it. */
constexpr bool hasGraphicsApi(GraphicsApi api) {
#ifdef _WIN32
    return api >= GraphicsApi::Automatic && api <= GraphicsApi::Direct3D12;
#else
    return api >= GraphicsApi::Automatic && api <= GraphicsApi::Vulkan;
#endif
}

/** The graphics card that one draws with. */
struct ApiCard {
    /** Empty: games can't be drawn with it here. */
    std::string name;
    /** Its driver's version, as its maker writes it; Vulkan's only. */
    std::string driver = {};
    /** What GraphicsApi::Automatic chooses (for Vulkan, see VulkanDevice::isGood). */
    bool good = false;
};
/** Tries Vulkan on the window. */
ApiCard cardOf(const libretrodroid::VulkanWindow& window);

/** Starts [card]'s driver, with nothing to draw on. The first time takes a while, up to many seconds on some computers; the next ones don't. */
void wakeVulkan(const CardChoice& card);

/** The same as above for Direct3D 11 or 12; null: only Windows has it. */
std::shared_ptr<const libretrodroid::Direct3DWindow> direct3DWindow(GraphicsApi api, unsigned long long id, bool vsync, const CardChoice& card);
ApiCard cardOf(const libretrodroid::Direct3DWindow& window);

/** The names of those that Vulkan or Direct3D can use. It may take a moment: it starts their drivers. */
std::vector<std::string> graphicsCards();

/** Something draws with these from now on: for the log and the version info. On any thread. */
void tellGraphics(const std::string& used);
/** The last ones; empty: nothing was drawn yet. */
std::string graphicsUsed();

} // namespace app
