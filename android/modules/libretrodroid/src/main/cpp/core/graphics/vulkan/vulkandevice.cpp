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

#include "vulkandevice.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>

#include "coreshield.h"
#include "log.h"
#include "platform.h"

namespace libretrodroid {

static constexpr const char* PORTABILITY_SUBSET = "VK_KHR_portability_subset";
static constexpr const char* SURFACE_CAPABILITIES2 = "VK_KHR_get_surface_capabilities2";
static constexpr const char* PRESENT_ID = "VK_KHR_present_id";
static constexpr const char* PRESENT_WAIT = "VK_KHR_present_wait";
static constexpr const char* PROPERTIES2 = "VK_KHR_get_physical_device_properties2";

/** What the driver lists, whatever [list]'s other parameters are. */
template<typename T, typename List>
static std::vector<T> listed(List list) {
    uint32_t count = 0;
    list(&count, nullptr);
    std::vector<T> result(count);
    if (count > 0) list(&count, result.data());
    result.resize(count);
    return result;
}

static bool contains(const std::vector<VkExtensionProperties>& extensions, const char* name) {
    return std::any_of(extensions.begin(), extensions.end(), [name](const auto& each) { return std::strcmp(each.extensionName, name) == 0; });
}

/** [names] with those of [more] that it doesn't have. */
static std::vector<const char*> joined(const char* const* names, uint32_t count, const std::vector<const char*>& more) {
    std::vector<const char*> result(names, names + count);
    for (const char* each : more) {
        if (std::none_of(result.begin(), result.end(), [each](const char* name) { return std::strcmp(name, each) == 0; })) result.push_back(each);
    }
    return result;
}

void VulkanDevice::check(VkResult result, const char* what) {
    if (result < 0) throw std::runtime_error(std::string("Vulkan: ") + what + " (error " + std::to_string(int(result)) + ")");
}

VulkanDevice::VulkanDevice(const VulkanWindow* window, const Negotiation* negotiation, bool forCore) : window(window) {
    vk.vkGetInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(platform::vulkanLoader());
    if (vk.vkGetInstanceProcAddr == nullptr) throw std::runtime_error("There is no Vulkan driver");
#define LIBRETRODROID_VULKAN_LOAD(name) vk.name = reinterpret_cast<PFN_##name>(vk.vkGetInstanceProcAddr(instance, #name));
    LIBRETRODROID_VULKAN_GLOBAL_FUNCTIONS(LIBRETRODROID_VULKAN_LOAD)
    if (vk.vkCreateInstance == nullptr) throw std::runtime_error("The Vulkan driver doesn't work");
    coreshield::start(vk.vkGetInstanceProcAddr);
    try {
        makeInstance(negotiation);
        LIBRETRODROID_VULKAN_INSTANCE_FUNCTIONS(LIBRETRODROID_VULKAN_LOAD)
        if (window != nullptr && window->createSurface) {
            LIBRETRODROID_VULKAN_SURFACE_FUNCTIONS(LIBRETRODROID_VULKAN_LOAD)
            surface = window->createSurface(instance, vk.vkGetInstanceProcAddr);
            if (surface == VK_NULL_HANDLE) throw std::runtime_error("Vulkan can't draw on the window");
        }
#undef LIBRETRODROID_VULKAN_LOAD
        gpu = chooseGpu();
        if (negotiation == nullptr || !makeDeviceWithCore(*negotiation)) makeDevice(forCore);
#define LIBRETRODROID_VULKAN_LOAD(name) vk.name = reinterpret_cast<PFN_##name>(vk.vkGetDeviceProcAddr(device, #name));
        LIBRETRODROID_VULKAN_DEVICE_FUNCTIONS(LIBRETRODROID_VULKAN_LOAD)
        if (surface != VK_NULL_HANDLE) {
            LIBRETRODROID_VULKAN_SWAPCHAIN_FUNCTIONS(LIBRETRODROID_VULKAN_LOAD)
            if (vk.vkCreateSwapchainKHR == nullptr) throw std::runtime_error("Vulkan can't draw on windows");
            // The only thing that drivers may not have of what showing pictures needs.
            VkSurfaceCapabilitiesKHR can {};
            check(vk.vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surface, &can), "the window is gone");
            if ((can.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) == 0) throw std::runtime_error("Vulkan can't copy pictures to the window");
            if (tellsWhenShown) {
                LIBRETRODROID_VULKAN_SHOWN_FUNCTIONS(LIBRETRODROID_VULKAN_LOAD)
                tellsWhenShown = vk.vkWaitForPresentKHR != nullptr;
            }
        }
#undef LIBRETRODROID_VULKAN_LOAD
    } catch (...) {
        destroy();
        throw;
    }
    VkPhysicalDeviceProperties about {};
    vk.vkGetPhysicalDeviceProperties(gpu, &about);
    largestPicture = about.limits.maxImageDimension2D;
    LOGI("Vulkan %u.%u.%u on %s", VK_VERSION_MAJOR(about.apiVersion), VK_VERSION_MINOR(about.apiVersion), VK_VERSION_PATCH(about.apiVersion), about.deviceName);
}

VulkanDevice::~VulkanDevice() { destroy(); }

void VulkanDevice::destroy() {
    // What the core made of its own on the device goes before it.
    if (coreDestroyDevice != nullptr) coreDestroyDevice();
    if (device != VK_NULL_HANDLE) {
        const auto destroyDevice = reinterpret_cast<PFN_vkDestroyDevice>(vk.vkGetDeviceProcAddr(device, "vkDestroyDevice"));
        destroyDevice(device, nullptr);
    }
    if (surface != VK_NULL_HANDLE) vk.vkDestroySurfaceKHR(instance, surface, nullptr);
    if (instance != VK_NULL_HANDLE) {
        const auto destroyInstance = reinterpret_cast<PFN_vkDestroyInstance>(vk.vkGetInstanceProcAddr(instance, "vkDestroyInstance"));
        destroyInstance(instance, nullptr);
    }
}

void VulkanDevice::dropSurface() {
    vk.vkDestroySurfaceKHR(instance, surface, nullptr);
    surface = VK_NULL_HANDLE;
}

void VulkanDevice::remakeSurface() {
    dropSurface();
    surface = window->createSurface(instance, vk.vkGetInstanceProcAddr);
    VkBool32 shows = VK_FALSE;
    if (surface != VK_NULL_HANDLE) vk.vkGetPhysicalDeviceSurfaceSupportKHR(gpu, queueFamily, surface, &shows);
    if (!shows) throw std::runtime_error("Vulkan can't draw on the window any more");
}

// The instance

VkInstance VulkanDevice::createInstanceForCore(void* self, const VkInstanceCreateInfo* info) {
    return static_cast<VulkanDevice*>(self)->createInstance(*info);
}

/** With what our window needs. Null if it can't be. */
VkInstance VulkanDevice::createInstance(VkInstanceCreateInfo info) {
    const auto available = listed<VkExtensionProperties>([this](uint32_t* count, VkExtensionProperties* all) {
        vk.vkEnumerateInstanceExtensionProperties(nullptr, count, all);
    });
    std::vector<const char*> needed;
    if (window != nullptr) needed = window->instanceExtensions;
    // Cores look their graphics card up with the first, and count on the second even if nothing is shown.
    // The last is for VulkanWindow::imagesInfo.
    for (const char* each : {PROPERTIES2, VK_KHR_SURFACE_EXTENSION_NAME, SURFACE_CAPABILITIES2}) if (contains(available, each)) needed.push_back(each);
    const auto extensions = joined(info.ppEnabledExtensionNames, info.enabledExtensionCount, needed);
    info.enabledExtensionCount = uint32_t(extensions.size());
    info.ppEnabledExtensionNames = extensions.data();
    VkInstance made = VK_NULL_HANDLE;
    const auto result = vk.vkCreateInstance(&info, nullptr, &made);
    if (result == VK_SUCCESS) return made;
    LOGE("Vulkan: no instance (error %d)", int(result));
    return VK_NULL_HANDLE;
}

void VulkanDevice::makeInstance(const Negotiation* negotiation) {
    VkApplicationInfo about {VK_STRUCTURE_TYPE_APPLICATION_INFO};
    about.pApplicationName = about.pEngineName = "NeoBandit";
    about.apiVersion = VK_API_VERSION_1_0;
    if (negotiation != nullptr && negotiation->get_application_info != nullptr) {
        if (const auto* own = negotiation->get_application_info()) about = *own;
    }
    // At least 1.1, where there is one: some cores ask for 1.0 and use what 1.1 has (PPSSPP).
    const auto version = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(vk.vkGetInstanceProcAddr(nullptr, "vkEnumerateInstanceVersion"));
    uint32_t newest = VK_API_VERSION_1_0;
    if (version != nullptr) version(&newest);
    about.apiVersion = std::max<uint32_t>(about.apiVersion, newest >= VK_API_VERSION_1_1 ? VK_API_VERSION_1_1 : VK_API_VERSION_1_0);
    if (negotiation != nullptr && negotiation->interface_version >= 2 && negotiation->create_instance != nullptr) {
        instance = negotiation->create_instance(&coreshield::instanceFunction, &about, &createInstanceForCore, this);
        if (instance == VK_NULL_HANDLE) LOGW("The core couldn't make its Vulkan instance: a plain one is used");
    }
    if (instance == VK_NULL_HANDLE) {
        VkInstanceCreateInfo info {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        info.pApplicationInfo = &about;
        instance = createInstance(info);
    }
    if (instance == VK_NULL_HANDLE) throw std::runtime_error("Vulkan doesn't work on this computer");
}

// The graphics card

/** One that draws, computes (for cores) and shows on our window. */
bool VulkanDevice::findQueueFamily(VkPhysicalDevice on, uint32_t* family) const {
    constexpr VkQueueFlags NEEDED = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT;
    const auto families = listed<VkQueueFamilyProperties>([&](uint32_t* count, VkQueueFamilyProperties* all) {
        vk.vkGetPhysicalDeviceQueueFamilyProperties(on, count, all);
    });
    for (uint32_t i = 0; i < families.size(); i++) {
        if ((families[i].queueFlags & NEEDED) != NEEDED) continue;
        VkBool32 shows = VK_TRUE;
        if (surface != VK_NULL_HANDLE && vk.vkGetPhysicalDeviceSurfaceSupportKHR(on, i, surface, &shows) != VK_SUCCESS) continue;
        if (!shows) continue;
        *family = i;
        return true;
    }
    return false;
}

VkPhysicalDevice VulkanDevice::chooseGpu() {
    const auto all = listed<VkPhysicalDevice>([this](uint32_t* count, VkPhysicalDevice* gpus) {
        vk.vkEnumeratePhysicalDevices(instance, count, gpus);
    });
    VkPhysicalDevice best = VK_NULL_HANDLE;
    int bestScore = -1;
    const bool savesPower = window != nullptr && window->savesPower;
    for (const auto each : all) {
        uint32_t family = 0;
        if (!findQueueFamily(each, &family)) continue;
        VkPhysicalDeviceProperties about {};
        vk.vkGetPhysicalDeviceProperties(each, &about);
        // The fast one of a laptop, or the one that saves its battery; the processor drawing by itself only when there's nothing else.
        const int score = window != nullptr && !window->card.empty() && window->card == about.deviceName ? 4
            : about.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? (savesPower ? 2 : 3)
            : about.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? (savesPower ? 3 : 2)
            : about.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU ? 0 : 1;
        if (score > bestScore) {
            best = each;
            bestScore = score;
        }
    }
    if (best == VK_NULL_HANDLE) throw std::runtime_error("No graphics card here works with Vulkan");
    return best;
}

bool VulkanDevice::isGood() const {
    VkPhysicalDeviceProperties about {};
    vk.vkGetPhysicalDeviceProperties(gpu, &about);
    // The processor drawing by itself (virtual machines) is faster at OpenGL; the drivers with only the first
    // Vulkan are the oldest ones; and PowerVR's draw many games wrong, so PPSSPP leaves them out too.
    constexpr uint32_t POWERVR = 0x1010;
    return about.deviceType != VK_PHYSICAL_DEVICE_TYPE_CPU && about.apiVersion >= VK_API_VERSION_1_1 && about.vendorID != POWERVR;
}

std::string VulkanDevice::driver() const {
    VkPhysicalDeviceProperties about {};
    vk.vkGetPhysicalDeviceProperties(gpu, &about);
    return std::string(about.deviceName) + ", " + std::to_string(about.driverVersion);
}

std::vector<std::string> VulkanDevice::cards() {
    VulkanFunctions vk;
    vk.vkGetInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(platform::vulkanLoader());
    if (vk.vkGetInstanceProcAddr == nullptr) return {};
    VkInstance instance = VK_NULL_HANDLE;
#define LIBRETRODROID_VULKAN_LOAD(name) vk.name = reinterpret_cast<PFN_##name>(vk.vkGetInstanceProcAddr(instance, #name));
    LIBRETRODROID_VULKAN_GLOBAL_FUNCTIONS(LIBRETRODROID_VULKAN_LOAD)
    const VkInstanceCreateInfo info {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    if (vk.vkCreateInstance == nullptr || vk.vkCreateInstance(&info, nullptr, &instance) != VK_SUCCESS) return {};
    LIBRETRODROID_VULKAN_INSTANCE_FUNCTIONS(LIBRETRODROID_VULKAN_LOAD)
#undef LIBRETRODROID_VULKAN_LOAD
    std::vector<std::string> result;
    for (const auto each : listed<VkPhysicalDevice>([&](uint32_t* count, VkPhysicalDevice* gpus) { vk.vkEnumeratePhysicalDevices(instance, count, gpus); })) {
        VkPhysicalDeviceProperties about {};
        vk.vkGetPhysicalDeviceProperties(each, &about);
        // Two drivers for the same one (Linux), or two of the same.
        const bool known = std::find(result.begin(), result.end(), about.deviceName) != result.end();
        if (!known && about.deviceType != VK_PHYSICAL_DEVICE_TYPE_CPU) result.emplace_back(about.deviceName);
    }
    vk.vkDestroyInstance(instance, nullptr);
    return result;
}

std::vector<VkExtensionProperties> VulkanDevice::extensionsOf(VkPhysicalDevice on) const {
    return listed<VkExtensionProperties>([&](uint32_t* count, VkExtensionProperties* all) {
        vk.vkEnumerateDeviceExtensionProperties(on, nullptr, count, all);
    });
}

bool VulkanDevice::canTellWhenShown(VkPhysicalDevice on) const {
    if (surface == VK_NULL_HANDLE) return false;
    const auto available = extensionsOf(on);
    if (!contains(available, PRESENT_ID) || !contains(available, PRESENT_WAIT)) return false;
    auto ask = reinterpret_cast<PFN_vkGetPhysicalDeviceFeatures2>(vk.vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceFeatures2"));
    if (ask == nullptr) ask = reinterpret_cast<PFN_vkGetPhysicalDeviceFeatures2>(vk.vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceFeatures2KHR"));
    if (ask == nullptr) return false;
    VkPhysicalDevicePresentWaitFeaturesKHR wait {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR};
    VkPhysicalDevicePresentIdFeaturesKHR id {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR, &wait};
    VkPhysicalDeviceFeatures2 all {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &id};
    ask(on, &all);
    return id.presentId && wait.presentWait;
}

std::vector<const char*> VulkanDevice::neededDeviceExtensions(VkPhysicalDevice on) {
    std::vector<const char*> result;
    if (surface != VK_NULL_HANDLE) result.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    const auto available = extensionsOf(on);
    takesImagesInfo = surface != VK_NULL_HANDLE && window->imagesExtension != nullptr && contains(available, window->imagesExtension);
    if (takesImagesInfo) result.push_back(window->imagesExtension);
    // Drivers on top of another API want it (a Mac's).
    if (contains(available, PORTABILITY_SUBSET)) result.push_back(PORTABILITY_SUBSET);
    return result;
}

VkDevice VulkanDevice::createDeviceForCore(VkPhysicalDevice gpu, void* self, const VkDeviceCreateInfo* info) {
    return static_cast<VulkanDevice*>(self)->createDevice(gpu, *info);
}

VkDevice VulkanDevice::createDevice(VkPhysicalDevice on, VkDeviceCreateInfo info) {
    auto needed = neededDeviceExtensions(on);
    // Before what the core asks for.
    VkPhysicalDevicePresentWaitFeaturesKHR wait {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR, const_cast<void*>(info.pNext), VK_TRUE};
    VkPhysicalDevicePresentIdFeaturesKHR id {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR, &wait, VK_TRUE};
    tellsWhenShown = canTellWhenShown(on);
    if (tellsWhenShown) {
        needed.insert(needed.end(), {PRESENT_ID, PRESENT_WAIT});
        info.pNext = &id;
    }
    const auto extensions = joined(info.ppEnabledExtensionNames, info.enabledExtensionCount, needed);
    info.enabledExtensionCount = uint32_t(extensions.size());
    info.ppEnabledExtensionNames = extensions.data();
    VkDevice made = VK_NULL_HANDLE;
    const auto result = vk.vkCreateDevice(on, &info, nullptr, &made);
    if (result == VK_SUCCESS) return made;
    LOGE("Vulkan: no device (error %d)", int(result));
    return VK_NULL_HANDLE;
}

bool VulkanDevice::makeDeviceWithCore(const Negotiation& negotiation) {
    retro_vulkan_context made {};
    bool done = false;
    if (negotiation.interface_version >= 2 && negotiation.create_device2 != nullptr) {
        // Ours first, then the one that the core likes.
        for (const auto on : {gpu, VkPhysicalDevice(VK_NULL_HANDLE)}) {
            made = {};
            done = negotiation.create_device2(&made, instance, on, surface, &coreshield::instanceFunction, &createDeviceForCore, this);
            if (done) break;
        }
    } else if (negotiation.create_device != nullptr) {
        auto extensions = neededDeviceExtensions(gpu);
        const VkPhysicalDeviceFeatures features {};
        done = negotiation.create_device(&made, instance, gpu, surface, &coreshield::instanceFunction, extensions.data(), unsigned(extensions.size()), nullptr, 0, &features);
    } else {
        return false;
    }
    if (!done || made.device == VK_NULL_HANDLE) {
        LOGW("The core couldn't make its Vulkan device: a plain one is used");
        return false;
    }
    coreDestroyDevice = negotiation.destroy_device;
    gpu = made.gpu;
    device = made.device;
    queue = made.queue;
    queueFamily = made.queue_family_index;
    if (surface != VK_NULL_HANDLE && made.presentation_queue != made.queue) {
        throw std::runtime_error("The core's Vulkan queue can't draw on the window");
    }
    return true;
}

void VulkanDevice::makeDevice(bool forCore) {
    if (!findQueueFamily(gpu, &queueFamily)) throw std::runtime_error("The graphics card has no Vulkan queue to draw with");
    const float priority = 1;
    VkDeviceQueueCreateInfo queues {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queues.queueFamilyIndex = queueFamily;
    queues.queueCount = 1;
    queues.pQueuePriorities = &priority;
    VkPhysicalDeviceFeatures features {};
    if (forCore) {
        // It didn't say which it needs. The checks of every access only cost speed.
        vk.vkGetPhysicalDeviceFeatures(gpu, &features);
        features.robustBufferAccess = VK_FALSE;
    }
    VkDeviceCreateInfo info {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    info.queueCreateInfoCount = 1;
    info.pQueueCreateInfos = &queues;
    info.pEnabledFeatures = &features;
    device = createDevice(gpu, info);
    if (device == VK_NULL_HANDLE) throw std::runtime_error("The graphics card doesn't work with Vulkan");
    const auto getQueue = reinterpret_cast<PFN_vkGetDeviceQueue>(vk.vkGetDeviceProcAddr(device, "vkGetDeviceQueue"));
    getQueue(device, queueFamily, 0, &queue);
}

uint32_t VulkanDevice::memoryType(uint32_t bits, VkMemoryPropertyFlags wanted, VkMemoryPropertyFlags preferred) const {
    VkPhysicalDeviceMemoryProperties memory {};
    vk.vkGetPhysicalDeviceMemoryProperties(gpu, &memory);
    for (const auto flags : {wanted | preferred, wanted}) {
        for (uint32_t i = 0; i < memory.memoryTypeCount; i++) {
            if ((bits & (1u << i)) != 0 && (memory.memoryTypes[i].propertyFlags & flags) == flags) return i;
        }
    }
    throw std::runtime_error("The graphics card has no memory of the kind needed");
}

} // namespace libretrodroid
