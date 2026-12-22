// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "systemstats.h"

#include <algorithm>
#include <chrono>

#ifdef _WIN32
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <psapi.h>
#include <winioctl.h>

#include <cwchar>
#include <map>
#include <string>
#include <vector>
#else
#include <dlfcn.h>
#include <unistd.h>

#include <ctime>
#include <fstream>
#include <string>

#include "linuxgpu.h"
#include "stats/sensors.h"
#endif

namespace app {

namespace {

using std::chrono::steady_clock;

#ifdef _WIN32

double processSeconds() {
    FILETIME created, ended, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &created, &ended, &kernel, &user)) return 0;
    const auto value = [](const FILETIME& time) { return double(uint64_t(time.dwHighDateTime) << 32 | time.dwLowDateTime); };
    return (value(kernel) + value(user)) / 1e7;
}

void readMemory(SystemLoad& load) {
    MEMORYSTATUSEX all {};
    all.dwLength = sizeof all;
    if (!GlobalMemoryStatusEx(&all) || all.ullTotalPhys == 0) return;
    load.allMemory = float(all.dwMemoryLoad);
    PROCESS_MEMORY_COUNTERS own {};
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), &own, sizeof own)) load.appMemory = float(double(own.WorkingSetSize) * 100 / double(all.ullTotalPhys));
}

/** The graphics card's sensors, as the Task Manager reads them (d3dkmthk.h, which MinGW's lacks). */
std::optional<float> temperatureOf(LUID card) {
    struct Open { LUID luid; UINT handle; };
    struct Close { UINT handle; };
    struct Query { UINT handle; int type; void* data; UINT size; };
    struct Performance {
        ULONG adapter;
        ULONGLONG memoryFrequency, maxMemoryFrequency, maxMemoryFrequencyOverclocked, memoryBandwidth, pcieBandwidth;
        ULONG fan, power, temperature;
        UCHAR powerState;
    };
    constexpr int PERFORMANCE = 62;
    using Call = LONG(WINAPI*)(void*);
    static const HMODULE gdi = LoadLibraryW(L"gdi32.dll");
    const auto function = [](const char* name) { return reinterpret_cast<Call>(reinterpret_cast<void*>(GetProcAddress(gdi, name))); };
    static const auto open = function("D3DKMTOpenAdapterFromLuid"), close = function("D3DKMTCloseAdapter"), query = function("D3DKMTQueryAdapterInfo");
    if (open == nullptr || close == nullptr || query == nullptr) return std::nullopt;
    Open adapter {card, 0};
    if (open(&adapter) < 0) return std::nullopt;
    Performance performance {};
    Query question {adapter.handle, PERFORMANCE, &performance, sizeof performance};
    const bool known = query(&question) >= 0;
    Close closing {adapter.handle};
    close(&closing);
    // In tenths of a degree; 0 when the card doesn't say.
    if (!known || performance.temperature == 0 || performance.temperature > 1500) return std::nullopt;
    return float(performance.temperature) / 10;
}

/** The graphics cards' work, from the counters behind the Task Manager's. */
class Gpu {
public:
    Gpu() {
        if (PdhOpenQueryW(nullptr, 0, &query) != ERROR_SUCCESS) query = nullptr;
        if (query != nullptr && PdhAddEnglishCounterW(query, L"\\GPU Engine(*)\\Utilization Percentage", 0, &counter) != ERROR_SUCCESS) counter = nullptr;
        if (counter != nullptr) PdhCollectQueryData(query);
    }
    ~Gpu() { if (query != nullptr) PdhCloseQuery(query); }
    Gpu(const Gpu&) = delete;
    Gpu& operator=(const Gpu&) = delete;

    void read(SystemLoad& load) {
        if (counter == nullptr || PdhCollectQueryData(query) != ERROR_SUCCESS) return;
        DWORD size = 0, count = 0;
        if (PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &size, &count, nullptr) != PDH_STATUS(PDH_MORE_DATA)) return;
        // Aligned for its first member.
        std::vector<uint64_t> bytes(size / 8 + 1);
        auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(bytes.data());
        if (PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &size, &count, items) != ERROR_SUCCESS) return;

        using Card = std::pair<unsigned long, unsigned long>;
        std::map<Card, double> ours;
        std::map<Card, std::map<unsigned, double>> engines;
        for (DWORD i = 0; i < count; i++) {
            if (items[i].FmtValue.CStatus != ERROR_SUCCESS) continue;
            unsigned long process = 0, high = 0, low = 0;
            unsigned engine = 0;
            // "pid_1234_luid_0x00000000_0x0000ABCD_phys_0_eng_3_engtype_3D"
            if (std::swscanf(items[i].szName, L"pid_%lu_luid_0x%lx_0x%lx_phys_%*u_eng_%u", &process, &high, &low, &engine) != 4) continue;
            engines[{high, low}][engine] += items[i].FmtValue.doubleValue;
            if (process == GetCurrentProcessId()) ours[{high, low}] += items[i].FmtValue.doubleValue;
        }
        const auto card = std::max_element(ours.begin(), ours.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
        if (card == ours.end()) return;
        // Its busiest part, as the Task Manager says it.
        double most = 0;
        for (const auto& [engine, work] : engines[card->first]) most = std::max(most, work);
        load.gpu = float(std::min(most, 100.0));
        load.gpuTemperature = temperatureOf({DWORD(card->first.second), LONG(card->first.first)});
    }

private:
    PDH_HQUERY query = nullptr;
    PDH_HCOUNTER counter = nullptr;
};

/**
 * The processor's temperature. Its own sensor can only be read by a driver, which this app won't install; but the
 * computer's firmware often tells it too. As G-Helper does: first from the driver Asus' laptops come with, then from
 * Windows' thermal zones.
 */
class CpuTemperature {
public:
    CpuTemperature() {
        asus = CreateFileW(L"\\\\.\\ATKACPI", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (fromAsus()) return;
        if (PdhOpenQueryW(nullptr, 0, &query) != ERROR_SUCCESS) query = nullptr;
        // In kelvins.
        if (query != nullptr && PdhAddEnglishCounterW(query, L"\\Thermal Zone Information(*)\\Temperature", 0, &counter) != ERROR_SUCCESS) counter = nullptr;
    }
    ~CpuTemperature() {
        if (asus != INVALID_HANDLE_VALUE) CloseHandle(asus);
        if (query != nullptr) PdhCloseQuery(query);
    }
    CpuTemperature(const CpuTemperature&) = delete;
    CpuTemperature& operator=(const CpuTemperature&) = delete;

    std::optional<float> read() {
        if (const auto value = fromAsus()) return value;
        return fromZones();
    }

private:
    static std::optional<float> possible(double celsius) { return celsius > 5 && celsius < 120 ? std::optional(float(celsius)) : std::nullopt; }

    std::optional<float> fromAsus() const {
        if (asus == INVALID_HANDLE_VALUE) return std::nullopt;
        // "DSTS": only asks. Then the size of what follows, and what's asked: the processor's temperature.
        const uint32_t question[4] = {0x53545344, 8, 0x00120094, 0};
        uint32_t answer[4] = {};
        DWORD size = 0;
        if (!DeviceIoControl(asus, 0x0022240C, const_cast<uint32_t*>(question), sizeof question, answer, sizeof answer, &size, nullptr)) return std::nullopt;
        // With a mark that the laptop has it.
        return answer[0] < 0x10000 ? std::nullopt : possible(double(answer[0]) - 0x10000);
    }

    std::optional<float> fromZones() {
        if (counter == nullptr || PdhCollectQueryData(query) != ERROR_SUCCESS) return std::nullopt;
        DWORD size = 0, count = 0;
        if (PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &size, &count, nullptr) != PDH_STATUS(PDH_MORE_DATA)) return std::nullopt;
        std::vector<uint64_t> bytes(size / 8 + 1);
        auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(bytes.data());
        if (PdhGetFormattedCounterArrayW(counter, PDH_FMT_DOUBLE, &size, &count, items) != ERROR_SUCCESS) return std::nullopt;
        std::optional<float> hottest;
        for (DWORD i = 0; i < count; i++) {
            if (items[i].FmtValue.CStatus != ERROR_SUCCESS) continue;
            const std::wstring name = items[i].szName;
            const auto has = [&](const wchar_t* word) { return name.find(word) != std::wstring::npos; };
            // The usual names of the processor's; others are the battery's, the case's...
            if (!has(L"CPU") && !has(L"THRM") && !has(L"THM") && !has(L"TZ0")) continue;
            const double value = items[i].FmtValue.doubleValue - 273.15;
            auto& zone = zones.try_emplace(name, Zone {value, false}).first->second;
            // Some computers only have a number that never changes.
            zone.alive = zone.alive || value != zone.first;
            if (const auto celsius = possible(value); zone.alive && celsius && (!hottest || *celsius > *hottest)) hottest = celsius;
        }
        return hottest;
    }

    struct Zone { double first; bool alive; };
    std::map<std::wstring, Zone> zones;
    HANDLE asus = INVALID_HANDLE_VALUE;
    PDH_HQUERY query = nullptr;
    PDH_HCOUNTER counter = nullptr;
};

struct Sources {
    explicit Sources(bool) {}
    Gpu gpu;
    CpuTemperature cpu;
    void read(SystemLoad& load) {
        load.cpuTemperature = cpu.read();
        gpu.read(load);
    }
};

#else

double processSeconds() {
    timespec time {};
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &time);
    return double(time.tv_sec) + double(time.tv_nsec) / 1e9;
}

void readMemory(SystemLoad& load) {
    std::ifstream file("/proc/meminfo");
    std::string name, unit;
    double value = 0, total = 0, available = 0;
    while (file >> name >> value && std::getline(file, unit)) {
        if (name == "MemTotal:") total = value * 1024;
        if (name == "MemAvailable:") available = value * 1024;
    }
    if (total <= 0) return;
    load.allMemory = float((total - available) * 100 / total);
    if (const auto pages = lemuroid::stats::LinuxSensors().residentPages()) load.appMemory = float(double(*pages) * double(sysconf(_SC_PAGESIZE)) * 100 / total);
}

/** NVIDIA's own driver tells nothing in /sys: only through the library that comes with it. */
class Nvidia {
public:
    Nvidia() {
        library = dlopen("libnvidia-ml.so.1", RTLD_LAZY | RTLD_LOCAL);
        if (library == nullptr) return;
        const auto start = find<int()>("nvmlInit_v2");
        const auto first = find<int(unsigned, void**)>("nvmlDeviceGetHandleByIndex_v2");
        utilization = find<int(void*, unsigned*)>("nvmlDeviceGetUtilizationRates");
        temperature = find<int(void*, int, unsigned*)>("nvmlDeviceGetTemperature");
        if (start == nullptr || first == nullptr || start() != 0) return;
        started = true;
        if (first(0, &card) != 0) card = nullptr;
    }
    ~Nvidia() {
        const auto end = started ? find<int()>("nvmlShutdown") : nullptr;
        if (end != nullptr) end();
        if (library != nullptr) dlclose(library);
    }
    Nvidia(const Nvidia&) = delete;
    Nvidia& operator=(const Nvidia&) = delete;

    void read(SystemLoad& load) const {
        if (card == nullptr) return;
        // The chip's work and its memory's.
        unsigned rates[2] = {}, celsius = 0;
        if (utilization != nullptr && utilization(card, rates) == 0) load.gpu = float(rates[0]);
        if (temperature != nullptr && temperature(card, 0, &celsius) == 0) load.gpuTemperature = float(celsius);
    }

private:
    template<typename Function> Function* find(const char* name) const { return reinterpret_cast<Function*>(dlsym(library, name)); }

    void* library = nullptr;
    void* card = nullptr;
    bool started = false;
    int (*utilization)(void*, unsigned*) = nullptr;
    int (*temperature)(void*, int, unsigned*) = nullptr;
};

struct Sources {
    explicit Sources(bool isNvidia) { if (isNvidia) nvidia.emplace(); }
    lemuroid::stats::LinuxSensors sensors;
    LinuxGpu gpu;
    std::optional<Nvidia> nvidia;
    void read(SystemLoad& load) {
        load.cpuTemperature = sensors.cpuTemperature();
        if (nvidia) return nvidia->read(load);
        const auto card = gpu.read();
        load.gpu = card.usage ? card.usage : sensors.gpuUsage();
        load.gpuTemperature = card.temperature ? card.temperature : sensors.gpuTemperature();
    }
};

#endif

} // namespace

void SystemStats::start(const std::string& graphicsVendor) {
    if (thread.joinable()) return;
    ending = false;
    thread = std::thread([this, nvidia = graphicsVendor.starts_with("NVIDIA")] { run(nvidia); });
}

void SystemStats::stop() {
    if (!thread.joinable()) return;
    {
        const std::lock_guard guard(lock);
        ending = true;
        load = {};
    }
    wake.notify_one();
    thread.join();
}

SystemLoad SystemStats::latest() {
    const std::lock_guard guard(lock);
    return load;
}

void SystemStats::run(bool nvidia) {
    Sources sources(nvidia);
    const auto cores = std::max(1u, std::thread::hardware_concurrency());
    auto usedBefore = processSeconds();
    auto before = steady_clock::now();
    std::unique_lock guard(lock);
    while (!wake.wait_for(guard, std::chrono::seconds(1), [this] { return ending; })) {
        guard.unlock();
        SystemLoad now;
        const auto used = processSeconds();
        const auto time = steady_clock::now();
        now.cpu = std::clamp(float((used - usedBefore) * 100 / (std::chrono::duration<double>(time - before).count() * cores)), 0.0f, 100.0f);
        usedBefore = used;
        before = time;
        readMemory(now);
        sources.read(now);
        guard.lock();
        if (!ending) load = now;
    }
}

} // namespace app
