// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "windowgraphics.h"

#include <vector>

#include "graphics/vulkan/vulkangraphics.h"
#ifdef _WIN32
#include "graphics/direct3d/direct3dwindow.h"
#endif

namespace app {

/** The best one first. */
static std::vector<GraphicsApi> candidates(GraphicsApi wanted) {
    using enum GraphicsApi;
    std::vector<GraphicsApi> all;
    if (wanted == Automatic) all = {Vulkan, Direct3D11};
    else if (wanted == Direct3D12) all = {Direct3D12, Direct3D11};
    else if (wanted != OpenGL) all = {wanted};
    std::erase_if(all, [](GraphicsApi api) { return !hasGraphicsApi(api); });
    return all;
}

static ApiCard cardOf(const DrawnWith& with) { return with.vulkan ? cardOf(*with.vulkan) : cardOf(*with.direct3D); }

static DrawnWith on(GraphicsApi api, unsigned long long window, bool vsync, const CardChoice& card) {
    DrawnWith with;
    with.api = api;
    with.window = window;
    with.vsync = vsync;
    if (isDirect3D(api)) with.direct3D = direct3DWindow(api, window, vsync, card);
    else with.vulkan = vulkanWindow(window, vsync, card);
    return with;
}

WindowGraphics::~WindowGraphics() = default;

DrawnWith WindowGraphics::choose(GraphicsApi wanted, const std::string& card, bool vsync, const GetWindow& getWindow) {
    // Only looked at here, when something starts: a charger that comes or goes doesn't change a running game's card.
    auto now = cardChoice(card);
    if (chosenCard != now) {
        chosenCard = std::move(now);
        known.clear();
        dropShared();
    }
    if (wanted == GraphicsApi::OpenGL) dropShared();
    const bool automatic = wanted == GraphicsApi::Automatic;
    for (const auto api : candidates(wanted)) {
        const auto fits = [&] { return !known[api].name.empty() && (!automatic || known[api].good); };
        if ((known.contains(api) && !fits()) || (automatic && !startsOf(api).begin())) continue;
        auto with = on(api, getWindow(api), vsync, chosenCard);
        if (!known.contains(api)) known[api] = cardOf(with);
        // What draws with it begins it again.
        if (automatic) startsOf(api).cancel();
        if (!fits()) continue;
        with.card = known[api].name;
        with.driver = known[api].driver;
        return with;
    }
    return {};
}

std::shared_ptr<libretrodroid::Graphics> WindowGraphics::shared(const DrawnWith& with) {
    if (kept && !kept->isBroken() && keptFor == std::pair(with.api, with.window)) {
        kept->setVsync(with.vsync);
        return kept;
    }
    // Before the new one: two can't draw on a window.
    dropShared();
    if (with.direct3D) {
#ifdef _WIN32
        kept = libretrodroid::createDirect3D(with.direct3D, false);
#endif
    } else {
        // It uses the window's as long as it's there.
        struct Both {
            explicit Both(std::shared_ptr<const libretrodroid::VulkanWindow> on) : window(std::move(on)), graphics(window.get(), nullptr, false) {}
            const std::shared_ptr<const libretrodroid::VulkanWindow> window;
            libretrodroid::VulkanGraphics graphics;
        };
        const auto both = std::make_shared<Both>(with.vulkan);
        kept = std::shared_ptr<libretrodroid::Graphics>(both, &both->graphics);
    }
    keptFor = {with.api, with.window};
    return kept;
}

void WindowGraphics::wake(GraphicsApi wanted, const std::string& card) {
    const auto all = candidates(wanted);
    // Not after it crashed the app twice, whatever was chosen: the app would never open.
    if (all.empty() || !known.empty() || !startsOf(all.front()).begin()) return;
    const auto choice = cardChoice(card);
    if (isDirect3D(all.front())) cardOf(*direct3DWindow(all.front(), 0, true, choice));
    else wakeVulkan(choice);
    startsOf(all.front()).cancel();
}

void WindowGraphics::worked() {
    vulkanStarts.worked();
    direct3DStarts.worked();
}

void WindowGraphics::isDrawing() {
    constexpr std::chrono::seconds ENOUGH {5};
    for (auto* each : {&vulkanStarts, &direct3DStarts}) if (each->since() && std::chrono::steady_clock::now() - *each->since() > ENOUGH) each->worked();
}

void WindowGraphics::refuse(const DrawnWith& with, bool again) {
    // Not of another card, chosen since.
    if (known.contains(with.api)) known[with.api].good = again;
}

bool WindowGraphics::isBack(const DrawnWith& with) {
    auto& card = known[with.api] = cardOf(with);
    if (!card.name.empty()) return true;
    known.erase(with.api);
    return false;
}

} // namespace app
