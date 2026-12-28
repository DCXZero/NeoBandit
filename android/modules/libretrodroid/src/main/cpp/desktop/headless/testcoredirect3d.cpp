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

#include <windows.h>
#include <d3d11_1.h>
#include <wrl/client.h>

#include <cstdio>
#include <cstdlib>

#define HAVE_D3D11
#include "libretro_d3d.h"
#include "testcorehardware.h"

// How a core draws with libretro's Direct3D 11: on a picture of its own, left where shaders read their first one.

using Microsoft::WRL::ComPtr;

namespace {

void check(bool good, const char* what) {
    if (good) return;
    std::fprintf(stderr, "test core: %s\n", what);
    std::abort();
}

const retro_hw_render_interface_d3d11* shared = nullptr;
ComPtr<ID3D11RenderTargetView> target;
ComPtr<ID3D11ShaderResourceView> view;
ComPtr<ID3D11BlendState> blending;

} // namespace

void direct3DReset(retro_environment_t environment, unsigned width, unsigned height) {
    const retro_hw_render_interface* given = nullptr;
    check(environment(RETRO_ENVIRONMENT_GET_HW_RENDER_INTERFACE, &given) && given != nullptr, "no Direct3D interface");
    shared = reinterpret_cast<const retro_hw_render_interface_d3d11*>(given);
    check(shared->interface_type == RETRO_HW_RENDER_INTERFACE_D3D11 && shared->interface_version == RETRO_HW_RENDER_INTERFACE_D3D11_VERSION, "another interface");
    check(shared->device != nullptr && shared->context != nullptr && shared->D3DCompile != nullptr, "an empty interface");
    const CD3D11_TEXTURE2D_DESC about(DXGI_FORMAT_R8G8B8A8_UNORM, width, height, 1, 1, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET);
    ComPtr<ID3D11Texture2D> texture;
    check(SUCCEEDED(shared->device->CreateTexture2D(&about, nullptr, &texture)), "no picture");
    check(SUCCEEDED(shared->device->CreateRenderTargetView(texture.Get(), nullptr, &target)), "no target");
    check(SUCCEEDED(shared->device->CreateShaderResourceView(texture.Get(), nullptr, &view)), "no view");
    // Set once: the app must not lose it, nor draw with it.
    CD3D11_BLEND_DESC strange {CD3D11_DEFAULT()};
    strange.RenderTarget[0].RenderTargetWriteMask = 0;
    check(SUCCEEDED(shared->device->CreateBlendState(&strange, &blending)), "no blending");
    shared->context->OMSetBlendState(blending.Get(), nullptr, 0xFFFFFFFF);
    shared->context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
}

void direct3DDestroy() {
    target.Reset();
    view.Reset();
    blending.Reset();
    shared = nullptr;
}

void direct3DDraw(const float (&back)[4], const float (&front)[4], int x, int y, unsigned frontWidth, unsigned frontHeight) {
    auto* context = shared->context;
    ComPtr<ID3D11BlendState> kept;
    float factors[4];
    UINT mask = 0;
    context->OMGetBlendState(&kept, factors, &mask);
    D3D11_PRIMITIVE_TOPOLOGY shape = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    context->IAGetPrimitiveTopology(&shape);
    check(kept == blending && shape == D3D11_PRIMITIVE_TOPOLOGY_LINELIST, "the app changed the core's state");
    ID3D11ShaderResourceView* const none[1] = {};
    context->PSSetShaderResources(0, 1, none);
    context->OMSetRenderTargets(1, target.GetAddressOf(), nullptr);
    ComPtr<ID3D11DeviceContext1> newer;
    check(SUCCEEDED(context->QueryInterface(IID_PPV_ARGS(&newer))), "too old");
    context->ClearRenderTargetView(target.Get(), back);
    const D3D11_RECT inside {x, y, x + LONG(frontWidth), y + LONG(frontHeight)};
    newer->ClearView(target.Get(), front, &inside, 1);
    ID3D11RenderTargetView* const nothing[1] = {};
    context->OMSetRenderTargets(1, nothing, nullptr);
    context->PSSetShaderResources(0, 1, view.GetAddressOf());
}
