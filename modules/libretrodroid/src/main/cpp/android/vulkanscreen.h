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

#ifndef LIBRETRODROID_VULKANSCREEN_H
#define LIBRETRODROID_VULKANSCREEN_H

#include <jni.h>

#include <memory>
#include <string>

namespace libretrodroid {

struct VulkanWindow;

/** NeoBandit: the game view's surface, for Vulkan. It comes and goes with the app's screen. */
namespace vulkanscreen {

/** Its graphics card's name and driver, or nothing if Vulkan doesn't work here. [onlyGood]: or isn't good. */
std::string findDriver(bool onlyGood);

std::shared_ptr<const VulkanWindow> window();

/** [surface]: null: it's going away. Nothing may draw on the old one any more. */
void setSurface(JNIEnv* env, jobject surface);

} // namespace vulkanscreen

} // namespace libretrodroid

#endif // LIBRETRODROID_VULKANSCREEN_H
