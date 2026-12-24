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

// NeoBandit: platform.h for Linux without a window or sound card (headless runner, tests).
// Logs go to stderr; LEMUROID_LOG=debug|info|warn|error picks the lowest level shown (default warn).

#include <EGL/egl.h>
#include <dlfcn.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "graphics/vulkan/vulkanapi.h"
#include "platform.h"
#include "headlessaudio.h"

namespace libretrodroid {

namespace {

HeadlessAudioOutput* openedOutput = nullptr;

platform::LogLevel minimumLevel() {
    static const platform::LogLevel level = [] {
        const char* value = std::getenv("LEMUROID_LOG");
        if (value == nullptr) return platform::LogLevel::Warn;
        if (std::strcmp(value, "debug") == 0) return platform::LogLevel::Debug;
        if (std::strcmp(value, "info") == 0) return platform::LogLevel::Info;
        if (std::strcmp(value, "error") == 0) return platform::LogLevel::Error;
        return platform::LogLevel::Warn;
    }();
    return level;
}

// A graphics card's driver that crashes when loseVulkan() says so: nothing more works on that device.

PFN_vkGetInstanceProcAddr realInstanceFunction = nullptr;
PFN_vkGetDeviceProcAddr realDeviceFunction = nullptr;
PFN_vkCreateDevice realCreateDevice = nullptr;
PFN_vkQueueSubmit realSubmit = nullptr;
bool vulkanLost = false;

VKAPI_ATTR VkResult VKAPI_CALL submitUnlessLost(VkQueue queue, uint32_t count, const VkSubmitInfo* work, VkFence fence) {
    return vulkanLost ? VK_ERROR_DEVICE_LOST : realSubmit(queue, count, work, fence);
}

VKAPI_ATTR VkResult VKAPI_CALL createDevice(VkPhysicalDevice gpu, const VkDeviceCreateInfo* info, const VkAllocationCallbacks* memory, VkDevice* device) {
    vulkanLost = false;
    return realCreateDevice(gpu, info, memory, device);
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL deviceFunction(VkDevice device, const char* name) {
    const auto real = realDeviceFunction(device, name);
    if (std::strcmp(name, "vkQueueSubmit") != 0) return real;
    realSubmit = reinterpret_cast<PFN_vkQueueSubmit>(real);
    return reinterpret_cast<PFN_vkVoidFunction>(&submitUnlessLost);
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL instanceFunction(VkInstance instance, const char* name) {
    const auto real = realInstanceFunction(instance, name);
    if (std::strcmp(name, "vkGetDeviceProcAddr") == 0) {
        realDeviceFunction = reinterpret_cast<PFN_vkGetDeviceProcAddr>(real);
        return reinterpret_cast<PFN_vkVoidFunction>(&deviceFunction);
    }
    if (std::strcmp(name, "vkCreateDevice") == 0) {
        realCreateDevice = reinterpret_cast<PFN_vkCreateDevice>(real);
        return reinterpret_cast<PFN_vkVoidFunction>(&createDevice);
    }
    return real;
}

} // namespace

void loseVulkan() { vulkanLost = true; }

HeadlessAudioOutput::~HeadlessAudioOutput() {
    if (openedOutput == this) openedOutput = nullptr;
}

HeadlessAudioOutput* HeadlessAudioOutput::current() {
    return openedOutput;
}

int32_t HeadlessAudioOutput::open(AudioSource* audioSource, bool, int32_t) {
    source = audioSource;
    openedOutput = this;
    return SAMPLE_RATE;
}

const std::vector<int16_t>& HeadlessAudioOutput::pull(int32_t frames) {
    buffer.assign(static_cast<size_t>(std::max(frames, 0)) * 2, 0);
    if (started && source != nullptr && frames > 0) {
        source->render(buffer.data(), frames);
    }
    return buffer;
}

namespace platform {

void log(LogLevel level, const char* tag, const char* format, va_list args) {
    if (static_cast<int>(level) < static_cast<int>(minimumLevel())) return;
    static const char* const names[] = { "D", "I", "W", "E" };
    std::fprintf(stderr, "%s/%s: ", names[static_cast<int>(level)], tag);
    std::vfprintf(stderr, format, args);
    std::fputc('\n', stderr);
}

retro_proc_address_t glProcAddress(const char* symbol) {
    return eglGetProcAddress(symbol);
}

void* vulkanLoader() {
    static void* const library = dlopen("libvulkan.so.1", RTLD_NOW);
    if (library == nullptr) return nullptr;
    realInstanceFunction = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(library, "vkGetInstanceProcAddr"));
    return realInstanceFunction != nullptr ? reinterpret_cast<void*>(&instanceFunction) : nullptr;
}

std::unique_ptr<AudioOutput> createAudioOutput() {
    return std::make_unique<HeadlessAudioOutput>();
}

bool vfsInterface(retro_vfs_interface_info*) {
    return false;
}

bool microphoneInterface(retro_microphone_interface*) {
    return false;
}

} // namespace platform

} // namespace libretrodroid
