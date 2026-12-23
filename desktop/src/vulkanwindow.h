// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <memory>
#include <string>

namespace libretrodroid { struct VulkanWindow; }

namespace app {

/** For Vulkan to draw on a window: its number in the system. */
std::shared_ptr<const libretrodroid::VulkanWindow> vulkanWindow(unsigned long long id, bool vsync);

/** Tries Vulkan on it. The graphics card's name, or nothing if games can't be drawn that way here. */
std::string vulkanCard(const libretrodroid::VulkanWindow& window);

} // namespace app
