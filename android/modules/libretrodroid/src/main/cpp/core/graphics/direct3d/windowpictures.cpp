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

#include "windowpictures.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <stdexcept>

#include "direct3d11graphics.h"
#include "direct3d12graphics.h"
#include "log.h"

namespace libretrodroid {

#include "shaders.inc"

namespace direct3d {

void check(HRESULT result, const char* what) {
    if (SUCCEEDED(result)) return;
    char text[160];
    std::snprintf(text, sizeof(text), "Direct3D: %s (error %08lx)", what, static_cast<unsigned long>(result));
    throw std::runtime_error(text);
}

const CompiledShader* findShader(const std::string& name) {
    const auto found = std::find_if(std::begin(COMPILED_SHADERS), std::end(COMPILED_SHADERS), [&](const auto& each) { return name == each.name; });
    return found != std::end(COMPILED_SHADERS) ? &*found : nullptr;
}

void copyRow(uint8_t* to, const uint8_t* from, unsigned width, bool half, bool widened) {
    if (!widened) {
        std::memcpy(to, from, size_t(width) * (half ? 2 : 4));
        return;
    }
    for (unsigned x = 0; x < width; x++) {
        uint16_t pixel;
        std::memcpy(&pixel, from + 2 * x, sizeof(pixel));
        const unsigned red = pixel >> 11, green = pixel >> 5 & 63, blue = pixel & 31;
        *to++ = uint8_t(red << 3 | red >> 2);
        *to++ = uint8_t(green << 2 | green >> 4);
        *to++ = uint8_t(blue << 3 | blue >> 2);
        *to++ = 255;
    }
}

// Graphics cards

ComPtr<IDXGIFactory2> createFactory(bool checked) {
    static const auto create = systemFunction<HRESULT(WINAPI*)(UINT, REFIID, void**)>(L"dxgi.dll", "CreateDXGIFactory2");
    ComPtr<IDXGIFactory2> factory;
    if (checked && SUCCEEDED(create(DXGI_CREATE_FACTORY_DEBUG, IID_PPV_ARGS(&factory)))) return factory;
    check(create(0, IID_PPV_ARGS(&factory)), "no DXGI");
    return factory;
}

std::string nameOf(IDXGIAdapter1& adapter) {
    DXGI_ADAPTER_DESC1 about {};
    adapter.GetDesc1(&about);
    char name[4 * std::size(about.Description)] = {};
    WideCharToMultiByte(CP_UTF8, 0, about.Description, -1, name, sizeof(name) - 1, nullptr, nullptr);
    return name;
}

/** The best one for it first; the processor, which Windows calls "Basic Render Driver", isn't one. */
static std::vector<ComPtr<IDXGIAdapter1>> adapters(IDXGIFactory2& factory, bool savesPower) {
    ComPtr<IDXGIFactory6> sorted;
    factory.QueryInterface(IID_PPV_ARGS(&sorted));
    std::vector<ComPtr<IDXGIAdapter1>> result;
    for (UINT i = 0;; i++) {
        ComPtr<IDXGIAdapter1> adapter;
        const auto found = sorted
            ? sorted->EnumAdapterByGpuPreference(i, savesPower ? DXGI_GPU_PREFERENCE_MINIMUM_POWER : DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter))
            : factory.EnumAdapters1(i, &adapter);
        if (FAILED(found)) return result;
        DXGI_ADAPTER_DESC1 about {};
        if (SUCCEEDED(adapter->GetDesc1(&about)) && (about.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0) result.push_back(adapter);
    }
}

ComPtr<IDXGIAdapter1> chooseAdapter(IDXGIFactory2& factory, const std::string& card, bool savesPower) {
    const auto all = adapters(factory, savesPower);
    for (const auto& each : all) if (!card.empty() && nameOf(*each.Get()) == card) return each;
    return all.empty() ? nullptr : all.front();
}

// The window

WindowPictures::~WindowPictures() {
    if (taken != nullptr) CloseHandle(taken);
}

void WindowPictures::make(IDXGIFactory2& factory, IUnknown* drawsWith, HWND window, unsigned width, unsigned height) {
    // As RetroArch: tearing is what lets pictures not wait for the screen.
    BOOL tears = FALSE;
    ComPtr<IDXGIFactory5> newer;
    if (FAILED(factory.QueryInterface(IID_PPV_ARGS(&newer))) || FAILED(newer->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tears, sizeof(tears)))) tears = FALSE;
    flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT | (tears ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0);
    DXGI_SWAP_CHAIN_DESC1 about {};
    about.Width = width;
    about.Height = height;
    about.Format = FORMAT;
    about.SampleDesc.Count = 1;
    about.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    about.BufferCount = COUNT;
    // For the moment that the window takes to tell its new size.
    about.Scaling = DXGI_SCALING_STRETCH;
    about.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    about.AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED;
    about.Flags = flags;
    ComPtr<IDXGISwapChain1> made;
    check(factory.CreateSwapChainForHwnd(drawsWith, window, &about, nullptr, nullptr, &made), "can't draw on the window");
    check(made.As(&chain), "can't draw on the window");
    // Full screen is the app's: a window as big as the screen, which Windows shows as fast.
    factory.MakeWindowAssociation(window, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER);
    if (SUCCEEDED(chain->SetMaximumFrameLatency(1))) taken = chain->GetFrameLatencyWaitableObject();
    madeWidth = width;
    madeHeight = height;
    waited = false;
}

void WindowPictures::resize(unsigned width, unsigned height) {
    check(chain->ResizeBuffers(COUNT, width, height, FORMAT, flags), "can't draw on the window's new size");
    madeWidth = width;
    madeHeight = height;
}

HRESULT WindowPictures::show(bool vsync) {
    // Those that nobody waited for are counted too, and the first one is free.
    if (vsync && !waited && taken != nullptr) while (WaitForSingleObject(taken, 0) == WAIT_OBJECT_0) {}
    const auto result = chain->Present(vsync ? 1 : 0, !vsync && (flags & DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING) != 0 ? DXGI_PRESENT_ALLOW_TEARING : 0);
    // Not forever: a hidden window may not be shown again.
    constexpr DWORD MOST = 100;
    waited = false;
    // Nobody sees it (a locked screen): about as slow as one, or games would run faster.
    if (result == DXGI_STATUS_OCCLUDED) Sleep(16);
    else if (vsync && SUCCEEDED(result) && taken != nullptr) waited = WaitForSingleObject(taken, MOST) == WAIT_OBJECT_0;
    return result;
}

} // namespace direct3d

// What the app uses

std::unique_ptr<Graphics> createDirect3D(std::shared_ptr<const Direct3DWindow> window, bool forCore) {
    if (window->version >= 12 && !forCore) return std::make_unique<direct3d::Direct3D12Graphics>(std::move(window));
    return std::make_unique<direct3d::Direct3D11Graphics>(std::move(window), forCore);
}

std::string direct3DCard(const Direct3DWindow& window) {
    try {
        return window.version >= 12 ? direct3d::Direct3D12Graphics::card(window) : direct3d::Direct3D11Graphics::card(window);
    } catch (const std::exception& problem) {
        LOGE("%s", problem.what());
        return {};
    }
}

std::vector<std::string> direct3DCards() {
    std::vector<std::string> names;
    try {
        for (const auto& each : direct3d::adapters(*direct3d::createFactory().Get(), false)) names.push_back(direct3d::nameOf(*each.Get()));
    } catch (const std::exception&) {}
    return names;
}

} // namespace libretrodroid
