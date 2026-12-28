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

#ifndef LIBRETRODROID_PLATFORM_H
#define LIBRETRODROID_PLATFORM_H

#include <cstdarg>
#include <memory>

#include "libretro.h"

namespace libretrodroid {

class AudioOutput;

/**
 * NeoBandit: what the portable engine (core/) needs from the system it runs on. Each platform
 * (android/, desktop...) implements these functions once; core/ never includes system headers
 * such as JNI, EGL, Oboe or Android's.
 */
namespace platform {

enum class LogLevel { Debug, Info, Warn, Error };

void log(LogLevel level, const char* tag, const char* format, va_list args);

/** The graphics driver's function for [symbol], for hardware-rendered cores. */
retro_proc_address_t glProcAddress(const char* symbol);

#ifdef LEMUROID_VULKAN
/** The Vulkan library's vkGetInstanceProcAddr. Null: there is no Vulkan. */
void* vulkanLoader();
#endif

/** The audio output of this system (sound card, Oboe...). Never null. */
std::unique_ptr<AudioOutput> createAudioOutput();

/** The frontend file layer offered to cores. False: cores use their own file access. */
bool vfsInterface(retro_vfs_interface_info* info);

/** The microphone offered to cores. False: no microphone on this system. */
bool microphoneInterface(retro_microphone_interface* microphone);

} // namespace platform

} // namespace libretrodroid

#endif //LIBRETRODROID_PLATFORM_H
