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

#ifndef LIBRETRODROID_WINDOWPICTURES_H
#define LIBRETRODROID_WINDOWPICTURES_H

#include <windows.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <string>
#include <vector>

#include "../compiledshader.h"
#include "direct3dwindow.h"

namespace libretrodroid::direct3d {

using Microsoft::WRL::ComPtr;

/** Throws when [result] is an error. */
void check(HRESULT result, const char* what);

/** A function of one of Windows' own libraries, loaded when it's first needed. */
template<typename Function>
Function systemFunction(const wchar_t* library, const char* name) {
    const auto loaded = LoadLibraryExW(library, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    const auto found = loaded != nullptr ? GetProcAddress(loaded, name) : nullptr;
    if (found == nullptr) throw std::runtime_error(std::string("Windows has no ") + name);
    return reinterpret_cast<Function>(reinterpret_cast<void*>(found));
}

ComPtr<IDXGIFactory2> createFactory(bool checked = false);
/** The one to draw with, as the app wants. Without a graphics card, the processor. Null: Windows chooses. */
ComPtr<IDXGIAdapter1> chooseAdapter(IDXGIFactory2& factory, const std::string& card, bool savesPower);
std::string nameOf(IDXGIAdapter1& adapter);

/** A row of a core's picture. [half]: 16 bits a pixel; [widened]: into 32, for drivers that don't take those. */
void copyRow(uint8_t* to, const uint8_t* from, unsigned width, bool half, bool widened);
/** Null: it isn't there. */
const CompiledShader* findShader(const std::string& name);

/** The pictures that a window shows, one after another: the same for Direct3D 11 and 12. */
class WindowPictures {
public:
    static constexpr UINT COUNT = 3;
    static constexpr DXGI_FORMAT FORMAT = DXGI_FORMAT_R8G8B8A8_UNORM;

    WindowPictures() = default;
    ~WindowPictures();
    WindowPictures(const WindowPictures&) = delete;
    WindowPictures& operator=(const WindowPictures&) = delete;

    /** [drawsWith]: the device of 11, or the queue of 12. */
    void make(IDXGIFactory2& factory, IUnknown* drawsWith, HWND window, unsigned width, unsigned height);
    /** Nothing may use the old ones any more. */
    void resize(unsigned width, unsigned height);
    bool fits(unsigned width, unsigned height) const { return chain && madeWidth == width && madeHeight == height; }
    /** Shows the one that was drawn, and waits until the screen takes it: so what comes next is as new as it can be. */
    HRESULT show(bool vsync);

    ComPtr<IDXGISwapChain3> chain;

private:
    UINT flags = 0;
    HANDLE taken = nullptr;
    unsigned madeWidth = 0, madeHeight = 0;
    bool waited = true;
};

} // namespace libretrodroid::direct3d

#endif // LIBRETRODROID_WINDOWPICTURES_H
