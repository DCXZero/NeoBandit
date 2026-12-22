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

#include <cwchar>
#include <map>
#include <string>
#include <vector>
#else
#include <unistd.h>

#include <ctime>
#include <fstream>
#include <string>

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

struct Sources {
    Gpu gpu;
    // Windows gives programs no processor temperature.
    void read(SystemLoad& load) { gpu.read(load); }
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

struct Sources {
    lemuroid::stats::LinuxSensors sensors;
    void read(SystemLoad& load) {
        load.cpuTemperature = sensors.cpuTemperature();
        load.gpu = sensors.gpuUsage();
        load.gpuTemperature = sensors.gpuTemperature();
    }
};

#endif

} // namespace

void SystemStats::start() {
    if (thread.joinable()) return;
    ending = false;
    thread = std::thread([this] { run(); });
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

void SystemStats::run() {
    Sources sources;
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
