// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#pragma once

#include <condition_variable>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace app {

/** How busy and hot the computer is, for the detailed FPS. Each is empty when it can't be known. */
struct SystemLoad {
    /** The app's share of all the processor's cores, in percent. */
    std::optional<float> cpu, cpuTemperature;
    /** Of the graphics card that draws the game, by every program. */
    std::optional<float> gpu, gpuTemperature;
    /** How much of the computer's memory the app uses, and every program together, in percent. */
    std::optional<float> appMemory, allMemory;
};

/** Measures it once a second on a thread of its own: asking the system takes a while. */
class SystemStats {
public:
    ~SystemStats() { stop(); }
    /** [graphicsVendor]: who made its driver, as OpenGL says it. */
    void start(const std::string& graphicsVendor);
    void stop();
    SystemLoad latest();

private:
    void run(bool nvidia);

    std::thread thread;
    std::mutex lock;
    std::condition_variable wake;
    bool ending = false;
    SystemLoad load;
};

} // namespace app
