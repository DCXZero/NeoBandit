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

// NeoBandit: platform.h for Linux and Windows without a window or sound card (headless runner, tests).
// Logs go to stderr; LEMUROID_LOG=debug|info|warn|error picks the lowest level shown (default warn).

#ifdef _WIN32
#include <d3d12.h>
#include <dxgi1_4.h>
#include <psapi.h>
#include <wrl/client.h>
#else
#include <EGL/egl.h>
#include <dlfcn.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "graphics/vulkan/vulkanapi.h"
#include "platform.h"
#include "headlessaudio.h"

namespace libretrodroid {

#ifdef _WIN32
/** Direct3D 12's ID3D12Device5, which MinGW's headers don't have yet: where its method is, after those in between.
 *  Not in a namespace without a name: the compiler would know that nothing here is one. */
struct RemovableDevice : ID3D12Device1 {
    virtual void STDMETHODCALLTYPE between1() = 0;
    virtual void STDMETHODCALLTYPE between2() = 0;
    virtual void STDMETHODCALLTYPE between3() = 0;
    virtual void STDMETHODCALLTYPE between4() = 0;
    virtual void STDMETHODCALLTYPE between5() = 0;
    virtual void STDMETHODCALLTYPE between6() = 0;
    virtual void STDMETHODCALLTYPE between7() = 0;
    virtual void STDMETHODCALLTYPE between8() = 0;
    virtual void STDMETHODCALLTYPE between9() = 0;
    virtual void STDMETHODCALLTYPE between10() = 0;
    virtual void STDMETHODCALLTYPE between11() = 0;
    virtual void STDMETHODCALLTYPE RemoveDevice() = 0;
};
static constexpr GUID REMOVABLE_DEVICE {0x8b4f173b, 0x2fea, 0x4b80, {0x8f, 0x58, 0x43, 0x07, 0x19, 0x1a, 0xb9, 0x5d}};
#endif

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

// A graphics card's driver that crashes when loseGraphicsCard() says so: nothing more works on that device.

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

/** The program's own memory now, in bytes. */
size_t usedMemory() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX now {};
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&now), sizeof(now));
    return now.PrivateUsage;
#else
    size_t all = 0, resident = 0;
    if (auto* file = std::fopen("/proc/self/statm", "r")) {
        if (std::fscanf(file, "%zu %zu", &all, &resident) != 2) resident = 0;
        std::fclose(file);
    }
    return resident * size_t(sysconf(_SC_PAGESIZE));
#endif
}

void loseGraphicsCard() {
    vulkanLost = true;
#ifdef _WIN32
    // Each graphics card has a single one in the whole program: Direct3D gives the engine's.
    using Microsoft::WRL::ComPtr;
    ComPtr<IDXGIFactory4> factory;
    ComPtr<IDXGIAdapter1> card;
    ComPtr<ID3D12Device> device;
    ComPtr<RemovableDevice> removable;
    if (FAILED(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)))) return;
    for (UINT i = 0; SUCCEEDED(factory->EnumAdapters1(i, &card)); i++) {
        if (SUCCEEDED(D3D12CreateDevice(card.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device))) &&
            SUCCEEDED(device->QueryInterface(REMOVABLE_DEVICE, &removable))) removable->RemoveDevice();
    }
#endif
}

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
#ifdef _WIN32
    (void) symbol;
    return nullptr;
#else
    return eglGetProcAddress(symbol);
#endif
}

void* vulkanLoader() {
#ifdef _WIN32
    static const auto library = LoadLibraryW(L"vulkan-1.dll");
    if (library == nullptr) return nullptr;
    realInstanceFunction = reinterpret_cast<PFN_vkGetInstanceProcAddr>(reinterpret_cast<void*>(GetProcAddress(library, "vkGetInstanceProcAddr")));
#else
    static void* const library = dlopen("libvulkan.so.1", RTLD_NOW);
    if (library == nullptr) return nullptr;
    realInstanceFunction = reinterpret_cast<PFN_vkGetInstanceProcAddr>(dlsym(library, "vkGetInstanceProcAddr"));
#endif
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
