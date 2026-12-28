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

#ifndef NEOBANDIT_TESTCOREHARDWARE_H
#define NEOBANDIT_TESTCOREHARDWARE_H

#include "libretro.h"

/** What of libretro's Vulkan interface the test core uses. */
struct VulkanTest {
    /** The version it makes the app's device with; 0: the app does it. */
    unsigned negotiation = 0;
    /** The app runs its commands, or it does itself, telling when with semaphores or not. */
    bool commands = false, semaphores = false;
};

/** When the game is loaded. */
void vulkanNegotiate(retro_environment_t environment, const VulkanTest& test);
void vulkanReset(retro_environment_t environment, unsigned maxWidth, unsigned maxHeight);
void vulkanDestroy();
/** A picture of one color, with a rectangle of another on it. */
void vulkanDraw(const float (&back)[4], const float (&front)[4], int x, int y, unsigned frontWidth, unsigned frontHeight);

/** The same with Direct3D 11. */
void direct3DReset(retro_environment_t environment, unsigned width, unsigned height);
void direct3DDestroy();
void direct3DDraw(const float (&back)[4], const float (&front)[4], int x, int y, unsigned frontWidth, unsigned frontHeight);

#endif // NEOBANDIT_TESTCOREHARDWARE_H
