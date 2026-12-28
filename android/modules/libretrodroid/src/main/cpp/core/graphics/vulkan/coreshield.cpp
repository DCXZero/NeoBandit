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

#include "coreshield.h"

#include <atomic>
#include <cstring>

namespace libretrodroid::coreshield {

namespace {

std::atomic<bool> lost { false };
PFN_vkGetInstanceProcAddr getInstanceFunction = nullptr;
PFN_vkGetDeviceProcAddr getDeviceFunction = nullptr;

/** One of the driver's functions, which does nothing after a crash. [NAME]: the pointer to its name. */
template<const char* const* NAME, typename Function>
struct Shielded;

template<const char* const* NAME, typename... Arguments>
struct Shielded<NAME, VkResult(VKAPI_PTR*)(Arguments...)> {
    static inline VkResult (VKAPI_PTR* real)(Arguments...) = nullptr;

    static VKAPI_ATTR VkResult VKAPI_CALL call(Arguments... arguments) {
        if (lost) return VK_SUCCESS;
        const auto result = real(arguments...);
        if (result != VK_ERROR_DEVICE_LOST) return result;
        lost = true;
        return VK_SUCCESS;
    }

    static bool take(const char* name, PFN_vkVoidFunction& function) {
        if (std::strcmp(name, *NAME) != 0) return false;
        real = reinterpret_cast<decltype(real)>(function);
        function = reinterpret_cast<PFN_vkVoidFunction>(&call);
        return true;
    }
};

PFN_vkGetSemaphoreCounterValueKHR realCounterValue = nullptr;

/** All that was waited for is done. */
VKAPI_ATTR VkResult VKAPI_CALL counterValue(VkDevice device, VkSemaphore semaphore, uint64_t* value) {
    const auto result = lost ? VK_ERROR_DEVICE_LOST : realCounterValue(device, semaphore, value);
    if (result != VK_ERROR_DEVICE_LOST) return result;
    lost = true;
    *value = UINT64_MAX;
    return VK_SUCCESS;
}

// Newer than the oldest headers this is built with: what it's given only passes through.
using Submit2 = VkResult (VKAPI_PTR*)(VkQueue queue, uint32_t count, const void* work, VkFence fence);

/** Those that say that the driver crashed. */
#define LIBRETRODROID_SHIELDED(F) \
    F(vkQueueSubmit, PFN_vkQueueSubmit) F(vkQueueWaitIdle, PFN_vkQueueWaitIdle) F(vkDeviceWaitIdle, PFN_vkDeviceWaitIdle) \
    F(vkWaitForFences, PFN_vkWaitForFences) F(vkGetFenceStatus, PFN_vkGetFenceStatus) \
    F(vkGetQueryPoolResults, PFN_vkGetQueryPoolResults) \
    F(vkWaitSemaphores, PFN_vkWaitSemaphoresKHR) F(vkWaitSemaphoresKHR, PFN_vkWaitSemaphoresKHR) \
    F(vkQueueSubmit2, Submit2) F(vkQueueSubmit2KHR, Submit2)
#define LIBRETRODROID_SHIELDED_NAME(name, type) constexpr const char* NAME_##name = #name;
LIBRETRODROID_SHIELDED(LIBRETRODROID_SHIELDED_NAME)

PFN_vkVoidFunction shielded(const char* name, PFN_vkVoidFunction function) {
    if (function == nullptr) return nullptr;
#define LIBRETRODROID_SHIELD(name_, type) if (Shielded<&NAME_##name_, type>::take(name, function)) return function;
    LIBRETRODROID_SHIELDED(LIBRETRODROID_SHIELD)
    if (std::strcmp(name, "vkGetSemaphoreCounterValue") == 0 || std::strcmp(name, "vkGetSemaphoreCounterValueKHR") == 0) {
        realCounterValue = reinterpret_cast<PFN_vkGetSemaphoreCounterValueKHR>(function);
        return reinterpret_cast<PFN_vkVoidFunction>(&counterValue);
    }
    return function;
}

} // namespace

void start(PFN_vkGetInstanceProcAddr real) {
    getInstanceFunction = real;
    lost = false;
}

bool crashed() { return lost; }
void crash() { lost = true; }

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL instanceFunction(VkInstance instance, const char* name) {
    if (std::strcmp(name, "vkGetInstanceProcAddr") == 0) return reinterpret_cast<PFN_vkVoidFunction>(&instanceFunction);
    const auto function = getInstanceFunction(instance, name);
    if (std::strcmp(name, "vkGetDeviceProcAddr") != 0 || function == nullptr) return shielded(name, function);
    getDeviceFunction = reinterpret_cast<PFN_vkGetDeviceProcAddr>(function);
    return reinterpret_cast<PFN_vkVoidFunction>(&deviceFunction);
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL deviceFunction(VkDevice device, const char* name) {
    if (std::strcmp(name, "vkGetDeviceProcAddr") == 0) return reinterpret_cast<PFN_vkVoidFunction>(&deviceFunction);
    return shielded(name, getDeviceFunction(device, name));
}

} // namespace libretrodroid::coreshield
