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

#ifndef LIBRETRODROID_CORESHIELD_H
#define LIBRETRODROID_CORESHIELD_H

#include "vulkanapi.h"

/**
 * What cores get Vulkan's functions through. Some end the whole app when the graphics card's driver crashes
 * (PPSSPP), or wait forever: here everything goes well for them, until the app starts over.
 */
namespace libretrodroid::coreshield {

/** Before each device. [real]: the loader's. */
void start(PFN_vkGetInstanceProcAddr real);
/** The driver crashed in one of the core's calls. */
bool crashed();
/** In one of ours: the core's do nothing more. */
void crash();

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL instanceFunction(VkInstance instance, const char* name);
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL deviceFunction(VkDevice device, const char* name);

} // namespace libretrodroid::coreshield

#endif // LIBRETRODROID_CORESHIELD_H
