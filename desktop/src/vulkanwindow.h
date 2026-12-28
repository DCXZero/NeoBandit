// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <memory>
#include <string>
#include <vector>

namespace libretrodroid { struct VulkanWindow; }

namespace app {

/** The graphics card for Vulkan. */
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
enum class GraphicsApi { Automatic, OpenGL, Vulkan };

struct VulkanCard {
    /** Empty: games can't be drawn with Vulkan here. */
    std::string name;
    /** What GraphicsApi::Automatic chooses (see VulkanDevice::isGood). */
    bool good = false;
};
/** Tries Vulkan on the window. */
VulkanCard vulkanCard(const libretrodroid::VulkanWindow& window);

/** Starts [card]'s driver, with nothing to draw on. The first time takes a while, up to many seconds on some computers; the next ones don't. */
void wakeVulkan(const CardChoice& card);

/** The names of those that Vulkan can use. It may take a moment: it starts their drivers. */
std::vector<std::string> graphicsCards();

} // namespace app
