// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#pragma once

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <string>

#include "datafolder.h"
#include "driverstarts.h"
#include "graphicsapi.h"

namespace libretrodroid { class Graphics; }

namespace app {

/** What a window is drawn with, ready for the engine: Vulkan's or Direct3D's; neither: it's OpenGL's turn. */
struct DrawnWith {
    GraphicsApi api = GraphicsApi::OpenGL;
    std::shared_ptr<const libretrodroid::VulkanWindow> vulkan;
    std::shared_ptr<const libretrodroid::Direct3DWindow> direct3D;
    /** The graphics card's name, and its driver's version if it's known. */
    std::string card, driver;
    unsigned long long window = 0;
    bool vsync = true;
    explicit operator bool() const { return api != GraphicsApi::OpenGL; }
};

/** Chooses between the APIs that draw on a window by themselves, all but OpenGL, and keeps their drivers. On the player's thread. */
class WindowGraphics {
public:
    explicit WindowGraphics(const DataFolder& data) : vulkanStarts(data.vulkanFile(), "Vulkan"), direct3DStarts(data.direct3DFile(), "Direct3D") {}
    ~WindowGraphics();

    /** Gets a window ready for the API, and gives its number in the system. */
    using GetWindow = std::function<unsigned long long(GraphicsApi)>;
    /** For something that starts. Automatic: Vulkan with a good driver, or else Direct3D 11, or else OpenGL. */
    DrawnWith choose(GraphicsApi wanted, const std::string& card, bool vsync, const GetWindow& getWindow);
    /**
     * The one of the whole app, for the full-screen UI and the games whose cores don't draw with it themselves. Made
     * again for each, some drivers and the programs that draw over games crash sooner or later (NVIDIA's overlay), and it's slow.
     */
    std::shared_ptr<libretrodroid::Graphics> shared(const DrawnWith& with);
    bool hasShared() const { return kept != nullptr; }
    void dropShared() { kept.reset(); }
    /** Starts the driver, with nothing to draw on: the first time may take seconds. */
    void wake(GraphicsApi wanted, const std::string& card);

    // Of the automatic choice: which ones are left.

    /** It draws from now on: see DriverStarts. */
    void starts(const DrawnWith& with) { startsOf(with.api).begin(); }
    void worked();
    /** Now and then while it draws. */
    void isDrawing();
    /** It crashed again and again: not for a month. */
    void crashes(const DrawnWith& with) { startsOf(with.api).failed(); }
    /** Not until the app closes; [again]: after all, yes. */
    void refuse(const DrawnWith& with, bool again = false);

    /** After a crash: asks its driver again, which may take a few seconds to start. */
    bool isBack(const DrawnWith& with);
    /** All of them are asked again, when they're needed. */
    void forget() { known.clear(); }

private:
    DriverStarts& startsOf(GraphicsApi api) { return api == GraphicsApi::Vulkan ? vulkanStarts : direct3DStarts; }

    DriverStarts vulkanStarts, direct3DStarts;
    CardChoice chosenCard;
    /** Not until something wants one, and others if the user chooses another card. */
    std::map<GraphicsApi, ApiCard> known;
    /** Null: not made yet. With the window that it's for. */
    std::shared_ptr<libretrodroid::Graphics> kept;
    std::pair<GraphicsApi, unsigned long long> keptFor;
};

} // namespace app
