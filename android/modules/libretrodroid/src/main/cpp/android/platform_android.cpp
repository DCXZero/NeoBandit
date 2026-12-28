/*
 *     Copyright (C) 2019  Filippo Scognamiglio
 *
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

// NeoBandit: platform.h for Android.

#include <android/log.h>
#include <EGL/egl.h>
#include <dlfcn.h>

#include "platform.h"
#include "oboeaudiooutput.h"
#include "vfs/vfs.h"
#include "microphone/microphoneinterface.h"

namespace libretrodroid::platform {

void log(LogLevel level, const char* tag, const char* format, va_list args) {
    int priority = ANDROID_LOG_ERROR;
    switch (level) {
        case LogLevel::Debug: priority = ANDROID_LOG_DEBUG; break;
        case LogLevel::Info: priority = ANDROID_LOG_INFO; break;
        case LogLevel::Warn: priority = ANDROID_LOG_WARN; break;
        case LogLevel::Error: priority = ANDROID_LOG_ERROR; break;
    }
    __android_log_vprint(priority, tag, format, args);
}

retro_proc_address_t glProcAddress(const char* symbol) {
    return eglGetProcAddress(symbol);
}

void* vulkanLoader() {
    // Android 7 is the first with one.
    static void* const library = dlopen("libvulkan.so", RTLD_NOW);
    return library != nullptr ? dlsym(library, "vkGetInstanceProcAddr") : nullptr;
}

std::unique_ptr<AudioOutput> createAudioOutput() {
    return std::make_unique<OboeAudioOutput>();
}

bool vfsInterface(retro_vfs_interface_info* info) {
    info->required_interface_version = VFS::SUPPORTED_VERSION;
    info->iface = VFS::getInterface();
    return true;
}

bool microphoneInterface(retro_microphone_interface* microphone) {
    *microphone = *MicrophoneInterface::getInterface();
    return true;
}

} // namespace libretrodroid::platform
