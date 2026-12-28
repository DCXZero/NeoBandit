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

#include "direct3d11graphics.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <stdexcept>
#include <utility>
#include <vector>

#include "log.h"

namespace libretrodroid::direct3d {

static_assert(sizeof(ShaderValues) == 15 * sizeof(float) && offsetof(ShaderValues, textureSize) == 16 && offsetof(ShaderValues, screenDensity) == 48,
              "as the shaders have it");

template<typename Work>
void Direct3D11Graphics::orStop(Work work) {
    try {
        work();
    } catch (const std::exception& problem) {
        LOGE("%s", problem.what());
        if (const auto why = device->GetDeviceRemovedReason(); why != S_OK) LOGE("The graphics card's driver stopped (error %08lx)", static_cast<unsigned long>(why));
        broken = true;
    }
}

// Pictures and shaders

class Direct3D11Graphics::Picture11 : public Picture {
public:
    Picture11(Direct3D11Graphics& owner, unsigned width, unsigned height, bool linear, bool mirrored)
        : Picture(width, height), linear(linear), mirrored(mirrored), owner(owner) {}

    void upload(const void* rows, size_t pitch) override {
        if (!image.texture || owner.isBroken()) return;
        // Rows with nothing between them: the driver may read up to the end of the last one's.
        const size_t row = size_t(width) * (half && !widened ? 2 : 4);
        if (pitch != row || widened) {
            tight.resize(row * height);
            for (unsigned y = 0; y < height; y++) copyRow(tight.data() + y * row, static_cast<const uint8_t*>(rows) + y * pitch, width, half, widened);
            rows = tight.data();
        }
        owner.context->UpdateSubresource(image.texture.Get(), 0, nullptr, rows, UINT(row), 0);
    }

    void setLinear(bool value) override { linear = value; }

    Image image;
    bool linear;
    const bool mirrored;
    /** See copyRow(). */
    bool half = false, widened = false;

private:
    Direct3D11Graphics& owner;
    std::vector<uint8_t> tight;
};

class Direct3D11Graphics::Shader11 : public Shader {
public:
    ComPtr<ID3D11VertexShader> vertex;
    ComPtr<ID3D11PixelShader> fragment;
    ComPtr<ID3D11InputLayout> layout;
    /** Its numbers; null: it has none. */
    ComPtr<ID3D11Buffer> constants;
};

std::unique_ptr<Shader> Direct3D11Graphics::createShader(const ShaderSource& source) {
    const auto* code = findShader(source.name);
    if (code == nullptr) {
        LOGE("No compiled shader %s: run makeshaders.py", source.name.c_str());
        return nullptr;
    }
    try {
        auto shader = std::make_unique<Shader11>();
        check(device->CreateVertexShader(code->vertex, code->vertexSize, nullptr, &shader->vertex), "no vertex shader");
        check(device->CreatePixelShader(code->fragment, code->fragmentSize, nullptr, &shader->fragment), "no pixel shader");
        // The positions, then the coordinates.
        static constexpr D3D11_INPUT_ELEMENT_DESC APART[] = {
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 1, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        };
        static constexpr D3D11_INPUT_ELEMENT_DESC OF_CORNER[] = {
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Corner, x), D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Corner, u), D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 2, DXGI_FORMAT_R8G8B8A8_UNORM, 0, offsetof(Corner, color), D3D11_INPUT_PER_VERTEX_DATA, 0},
        };
        check(device->CreateInputLayout(source.mesh ? OF_CORNER : APART, UINT(source.mesh ? std::size(OF_CORNER) : std::size(APART)), code->vertex, code->vertexSize, &shader->layout),
              "no input layout");
        auto numbers = code->bitsOf(source.constants);
        if (!numbers.empty()) {
            numbers.resize((numbers.size() + 3) / 4 * 4);
            const CD3D11_BUFFER_DESC about(UINT(numbers.size() * sizeof(uint32_t)), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_IMMUTABLE);
            const D3D11_SUBRESOURCE_DATA data {numbers.data(), 0, 0};
            check(device->CreateBuffer(&about, &data, &shader->constants), "no buffer");
        }
        return shader;
    } catch (const std::exception& problem) {
        LOGE("The shader %s: %s", source.name.c_str(), problem.what());
        return nullptr;
    }
}

Direct3D11Graphics::Image Direct3D11Graphics::makeImage(unsigned width, unsigned height, DXGI_FORMAT format, bool target) {
    Image made;
    const CD3D11_TEXTURE2D_DESC about(format, width, height, 1, 1, D3D11_BIND_SHADER_RESOURCE | (target ? D3D11_BIND_RENDER_TARGET : 0));
    check(device->CreateTexture2D(&about, nullptr, &made.texture), "no picture");
    check(device->CreateShaderResourceView(made.texture.Get(), nullptr, &made.view), "no picture view");
    if (target) check(device->CreateRenderTargetView(made.texture.Get(), nullptr, &made.target), "no picture to draw on");
    return made;
}

std::unique_ptr<Picture> Direct3D11Graphics::createPicture(unsigned width, unsigned height, PixelFormat format, bool linear) {
    auto picture = std::make_unique<Picture11>(*this, width, height, linear, false);
    picture->half = format == PixelFormat::RGB565;
    picture->widened = picture->half && !takesRgb565;
    if (!broken) orStop([&] {
        picture->image = makeImage(width, height,
            format == PixelFormat::RGB565 && takesRgb565 ? DXGI_FORMAT_B5G6R5_UNORM : format == PixelFormat::XRGB8888 ? DXGI_FORMAT_B8G8R8A8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM, false);
    });
    return picture;
}

std::unique_ptr<Picture> Direct3D11Graphics::createTarget(unsigned width, unsigned height, bool linear, bool mirrored) {
    auto picture = std::make_unique<Picture11>(*this, width, height, linear, mirrored);
    if (!broken) orStop([&] {
        picture->image = makeImage(width, height, WindowPictures::FORMAT, true);
        // One may be read before it's drawn on (the colors around the game mix with those before).
        static constexpr float NOTHING[4] = {};
        context->ClearRenderTargetView(picture->image.target.Get(), NOTHING);
    });
    return picture;
}

// Its start and end

ComPtr<ID3D11Device> Direct3D11Graphics::makeDevice(IDXGIFactory2& factory, const Direct3DWindow& window) {
    static const auto create = systemFunction<PFN_D3D11_CREATE_DEVICE>(L"d3d11.dll", "D3D11CreateDevice");
    const auto adapter = chooseAdapter(factory, window.card, window.savesPower);
    static constexpr D3D_FEATURE_LEVEL LEVELS[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    ComPtr<ID3D11Device> made;
    HRESULT result = E_FAIL;
    for (const bool checked : {true, false}) {
        if (checked && !window.checked) continue;
        const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT | (checked ? D3D11_CREATE_DEVICE_DEBUG : 0);
        const auto with = [&](IDXGIAdapter* on, D3D_DRIVER_TYPE type) {
            if (FAILED(result)) result = create(on, type, nullptr, flags, LEVELS, UINT(std::size(LEVELS)), D3D11_SDK_VERSION, &made, nullptr, nullptr);
        };
        if (adapter) with(adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN);
        with(nullptr, D3D_DRIVER_TYPE_HARDWARE);
        with(nullptr, D3D_DRIVER_TYPE_WARP);
    }
    check(result, "no graphics card to draw with");
    return made;
}

/** Of the card that it was made on, which isn't always the one asked for. */
static std::string nameOf(ID3D11Device& device) {
    ComPtr<IDXGIDevice> known;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIAdapter1> newer;
    if (FAILED(device.QueryInterface(IID_PPV_ARGS(&known))) || FAILED(known->GetAdapter(&adapter)) || FAILED(adapter.As(&newer))) return "?";
    return nameOf(*newer.Get());
}

std::string Direct3D11Graphics::card(const Direct3DWindow& window) { return nameOf(*makeDevice(*createFactory().Get(), window).Get()); }

Direct3D11Graphics::Direct3D11Graphics(std::shared_ptr<const Direct3DWindow> window, bool forCore)
    : window(std::move(window)), vsync(this->window->vsync), factory(createFactory(this->window->checked)), device(makeDevice(*factory.Get(), *this->window)) {
    device->GetImmediateContext(&context);
    const auto level = device->GetFeatureLevel();
    LOGI("Direct3D 11 (level %d.%d) on %s", int(level) >> 12, int(level) >> 8 & 15, nameOf(*device.Get()).c_str());
    largest = level >= D3D_FEATURE_LEVEL_11_0 ? D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION : D3D10_REQ_TEXTURE2D_U_OR_V_DIMENSION;
    UINT formats = 0;
    constexpr UINT NEEDED = D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE;
    takesRgb565 = SUCCEEDED(device->CheckFormatSupport(DXGI_FORMAT_B5G6R5_UNORM, &formats)) && (formats & NEEDED) == NEEDED;
    makeFixedParts();
    changeScreen(1, 1);
    if (!forCore) return;

    // The core's drawing and ours, each with its own state.
    ComPtr<ID3D11Device1> newer;
    check(device.As(&newer), "too old for cores");
    check(context.As(&switcher), "too old for cores");
    check(newer->CreateDeviceContextState(0, &level, 1, D3D11_SDK_VERSION, __uuidof(ID3D11Device1), nullptr, &ourState), "no state of our own");
    forCores.interface_type = RETRO_HW_RENDER_INTERFACE_D3D11;
    forCores.interface_version = RETRO_HW_RENDER_INTERFACE_D3D11_VERSION;
    forCores.handle = this;
    forCores.device = device.Get();
    forCores.context = context.Get();
    forCores.featureLevel = level;
    forCores.D3DCompile = systemFunction<pD3DCompile>(L"d3dcompiler_47.dll", "D3DCompile");
}

Direct3D11Graphics::~Direct3D11Graphics() {
    freeShaders();
    // The window's pictures only go once nothing is left to do with them: another API may want it next.
    shown.chain.Reset();
    context->ClearState();
    context->Flush();
    logChecks();
}

void Direct3D11Graphics::makeFixedParts() {
    for (int linear = 0; linear < 2; linear++) {
        for (int mirrored = 0; mirrored < 2; mirrored++) {
            CD3D11_SAMPLER_DESC about {CD3D11_DEFAULT()};
            about.Filter = linear ? D3D11_FILTER_MIN_MAG_MIP_LINEAR : D3D11_FILTER_MIN_MAG_MIP_POINT;
            about.AddressU = about.AddressV = mirrored ? D3D11_TEXTURE_ADDRESS_MIRROR : D3D11_TEXTURE_ADDRESS_CLAMP;
            check(device->CreateSamplerState(&about, &samplers[linear][mirrored]), "no sampler");
        }
    }
    CD3D11_BLEND_DESC mix {CD3D11_DEFAULT()};
    mix.RenderTarget[0].BlendEnable = TRUE;
    mix.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
    mix.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    // The window itself stays opaque.
    mix.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
    mix.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
    check(device->CreateBlendState(&mix, &over), "no blending");
    CD3D11_RASTERIZER_DESC whole {CD3D11_DEFAULT()};
    whole.CullMode = D3D11_CULL_NONE;
    whole.ScissorEnable = TRUE;
    check(device->CreateRasterizerState(&whole, &raster), "no rasterizer");
    CD3D11_DEPTH_STENCIL_DESC flat {CD3D11_DEFAULT()};
    flat.DepthEnable = FALSE;
    check(device->CreateDepthStencilState(&flat, &noDepth), "no depth state");
}

// Drawing

void Direct3D11Graphics::write(Buffer& buffer, D3D11_BIND_FLAG use, const void* data, size_t size) {
    if (size > buffer.size) {
        // In sixteens, as the shaders' values must be.
        const size_t bigger = (std::max({buffer.size * 2, size, size_t(64)}) + 15) / 16 * 16;
        const CD3D11_BUFFER_DESC about(UINT(bigger), use, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
        buffer = {};
        check(device->CreateBuffer(&about, nullptr, &buffer.buffer), "no buffer");
        buffer.size = bigger;
    }
    D3D11_MAPPED_SUBRESOURCE mapped {};
    check(context->Map(buffer.buffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped), "no way into a buffer");
    std::memcpy(mapped.pData, data, size);
    context->Unmap(buffer.buffer.Get(), 0);
}

void Direct3D11Graphics::setScreenSize(unsigned width, unsigned height) {
    if (!broken) orStop([&] { changeScreen(width, height); });
}

void Direct3D11Graphics::changeScreen(unsigned width, unsigned height) {
    width = std::max(width, 1u);
    height = std::max(height, 1u);
    if (width == screenWidth && height == screenHeight) return;
    screen = makeImage(width, height, WindowPictures::FORMAT, true);
    screenWidth = width;
    screenHeight = height;
    screenIsNew = true;
}

void Direct3D11Graphics::startScreen() {
    if (!std::exchange(screenIsNew, false)) return;
    static constexpr float BLACK[4] = {0, 0, 0, 1};
    context->ClearRenderTargetView(screen.target.Get(), BLACK);
}

void Direct3D11Graphics::drawOn(ID3D11RenderTargetView* target, unsigned width, unsigned height, const D3D11_VIEWPORT& viewport) {
    // It may be one that was just read.
    unbind();
    context->OMSetRenderTargets(1, &target, nullptr);
    context->RSSetViewports(1, &viewport);
    const D3D11_RECT whole {0, 0, LONG(width), LONG(height)};
    context->RSSetScissorRects(1, &whole);
}

void Direct3D11Graphics::unbind() {
    ID3D11ShaderResourceView* const none[2] = {};
    context->PSSetShaderResources(0, 2, none);
}

void Direct3D11Graphics::use(const Shader11& shader, const ShaderValues& values, bool blend) {
    write(shaderValues, D3D11_BIND_CONSTANT_BUFFER, &values, sizeof(values));
    ID3D11Buffer* const numbers[] = {shaderValues.buffer.Get(), shader.constants.Get()};
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->IASetInputLayout(shader.layout.Get());
    context->VSSetShader(shader.vertex.Get(), nullptr, 0);
    context->VSSetConstantBuffers(0, 2, numbers);
    context->GSSetShader(nullptr, nullptr, 0);
    context->PSSetShader(shader.fragment.Get(), nullptr, 0);
    context->PSSetConstantBuffers(0, 2, numbers);
    context->RSSetState(raster.Get());
    context->OMSetDepthStencilState(noDepth.Get(), 0);
    context->OMSetBlendState(blend ? over.Get() : nullptr, nullptr, 0xFFFFFFFF);
}

void Direct3D11Graphics::bind(const Picture11& picture, const Picture11& previous) {
    ID3D11ShaderResourceView* const views[] = {picture.image.view.Get(), previous.image.view.Get()};
    ID3D11SamplerState* const how[] = {samplers[picture.linear][picture.mirrored].Get(), samplers[previous.linear][previous.mirrored].Get()};
    context->PSSetShaderResources(0, 2, views);
    context->PSSetSamplers(0, 2, how);
}

void Direct3D11Graphics::draw(const Draw& draw) {
    const auto* picture = static_cast<const Picture11*>(draw.picture);
    const auto* previous = draw.previous != nullptr ? static_cast<const Picture11*>(draw.previous) : picture;
    const auto* target = static_cast<const Picture11*>(draw.target);
    if (broken || !picture->image.view) return;
    orStop([&] {
        // The corners. Direct3D's 1 is the first row, on the screen the top one.
        float places[24];
        std::copy_n(draw.vertices, 12, places);
        std::copy_n(draw.coordinates, 12, places + 12);
        if (target != nullptr) for (int i = 1; i < 12; i += 2) places[i] = -places[i];
        write(corners, D3D11_BIND_VERTEX_BUFFER, places, sizeof(places));

        if (target != nullptr) {
            drawOn(target->image.target.Get(), target->width, target->height, {0, 0, float(target->width), float(target->height), 0, 1});
        } else {
            startScreen();
            const auto& area = draw.area;
            if (area.width == 0 || area.height == 0) return;
            drawOn(screen.target.Get(), screenWidth, screenHeight,
                   {float(area.x), float(int(screenHeight) - area.y - int(area.height)), float(area.width), float(area.height), 0, 1});
        }
        use(static_cast<const Shader11&>(*draw.shader), draw.values, draw.blend);
        bind(*picture, *previous);
        ID3D11Buffer* const buffers[] = {corners.buffer.Get(), corners.buffer.Get()};
        constexpr UINT STRIDES[] = {2 * sizeof(float), 2 * sizeof(float)}, OFFSETS[] = {0, 12 * sizeof(float)};
        context->IASetVertexBuffers(0, 2, buffers, STRIDES, OFFSETS);
        context->Draw(6, 0);
    });
}

void Direct3D11Graphics::drawParts(const Shader& shader, const ShaderValues& values, const Mesh& mesh, const MeshPart* parts, size_t count) {
    if (!broken) orStop([&] {
        write(corners, D3D11_BIND_VERTEX_BUFFER, mesh.corners, mesh.cornerCount * sizeof(Corner));
        write(indices, D3D11_BIND_INDEX_BUFFER, mesh.indices, mesh.indexCount * sizeof(uint16_t));
        startScreen();
        drawOn(screen.target.Get(), screenWidth, screenHeight, {0, 0, float(screenWidth), float(screenHeight), 0, 1});
        use(static_cast<const Shader11&>(shader), values, true);
        constexpr UINT STRIDE = sizeof(Corner), OFFSET = 0;
        context->IASetVertexBuffers(0, 1, corners.buffer.GetAddressOf(), &STRIDE, &OFFSET);
        context->IASetIndexBuffer(indices.buffer.Get(), DXGI_FORMAT_R16_UINT, 0);
        const Picture11* bound = nullptr;
        for (size_t i = 0; i < count; i++) {
            const auto& part = parts[i];
            const auto* picture = static_cast<const Picture11*>(part.picture);
            if (!picture->image.view) continue;
            const LONG bottom = LONG(screenHeight) - part.inside.y;
            const D3D11_RECT inside {part.inside.x, bottom - LONG(part.inside.height), part.inside.x + LONG(part.inside.width), bottom};
            if (inside.right <= inside.left || inside.bottom <= inside.top) continue;
            if (std::exchange(bound, picture) != picture) bind(*picture, *picture);
            context->RSSetScissorRects(1, &inside);
            context->DrawIndexed(part.indexCount, part.firstIndex, 0);
        }
    });
}

void Direct3D11Graphics::readScreen(const Area& area, uint8_t* pixels) {
    // Black, if it can't.
    std::memset(pixels, 0, size_t(area.width) * area.height * 4);
    if (!broken && area.width > 0 && area.height > 0) orStop([&] {
        startScreen();
        const CD3D11_TEXTURE2D_DESC about(WindowPictures::FORMAT, area.width, area.height, 1, 1, 0, D3D11_USAGE_STAGING, D3D11_CPU_ACCESS_READ);
        ComPtr<ID3D11Texture2D> copy;
        check(device->CreateTexture2D(&about, nullptr, &copy), "no picture to read");
        const auto top = UINT(int(screenHeight) - area.y - int(area.height)), left = UINT(area.x);
        const D3D11_BOX box {left, top, 0, left + area.width, top + area.height, 1};
        context->CopySubresourceRegion(copy.Get(), 0, 0, 0, 0, screen.texture.Get(), 0, &box);
        D3D11_MAPPED_SUBRESOURCE mapped {};
        check(context->Map(copy.Get(), 0, D3D11_MAP_READ, 0, &mapped), "no way into a picture");
        for (unsigned y = 0; y < area.height; y++) {
            std::memcpy(pixels + size_t(y) * area.width * 4, static_cast<const uint8_t*>(mapped.pData) + size_t(y) * mapped.RowPitch, size_t(area.width) * 4);
        }
        context->Unmap(copy.Get(), 0);
    });
}

// The window

void Direct3D11Graphics::present() {
    if (!broken) orStop([this] { show(); });
}

void Direct3D11Graphics::skipPresent() {
    if (!broken) orStop([this] {
        // Not before the last one is done, as the window's pictures do: a slow graphics card would be left further and further behind.
        if (skipped) {
            BOOL done = FALSE;
            HRESULT result = S_FALSE;
            while ((result = context->GetData(skipped.Get(), &done, sizeof(done), 0)) == S_FALSE) Sleep(1);
            check(result, "it stopped working");
        } else {
            const CD3D11_QUERY_DESC about(D3D11_QUERY_EVENT);
            check(device->CreateQuery(&about, &skipped), "no way to know when it's done");
        }
        context->End(skipped.Get());
        context->Flush();
    });
}

void Direct3D11Graphics::show() {
    startScreen();
    if (window->window == nullptr) {
        context->Flush();
        return logChecks();
    }
    if (!shown.chain) shown.make(*factory.Get(), device.Get(), static_cast<HWND>(window->window), screenWidth, screenHeight);
    else if (!shown.fits(screenWidth, screenHeight)) shown.resize(screenWidth, screenHeight);
    {
        ComPtr<ID3D11Texture2D> next;
        check(shown.chain->GetBuffer(0, IID_PPV_ARGS(&next)), "no picture of the window");
        context->CopyResource(next.Get(), screen.texture.Get());
    }
    check(shown.show(vsync), "the window can't show a picture");
    logChecks();
}

void Direct3D11Graphics::logChecks() {
    ComPtr<ID3D11InfoQueue> queue;
    if (!window->checked || FAILED(device.As(&queue))) return;
    for (UINT64 i = 0; i < queue->GetNumStoredMessages(); i++) {
        SIZE_T size = 0;
        queue->GetMessage(i, nullptr, &size);
        std::vector<uint8_t> bytes(size);
        auto* message = reinterpret_cast<D3D11_MESSAGE*>(bytes.data());
        if (SUCCEEDED(queue->GetMessage(i, message, &size)) && message->Severity <= D3D11_MESSAGE_SEVERITY_WARNING) LOGE("Direct3D check: %s", message->pDescription);
    }
    queue->ClearStoredMessages();
}

// Cores that draw with it

const retro_hw_render_interface* Direct3D11Graphics::coreInterface() {
    return forCores.device != nullptr ? reinterpret_cast<const retro_hw_render_interface*>(&forCores) : nullptr;
}

void Direct3D11Graphics::saveCoreState() {
    if (ourState) switcher->SwapDeviceContextState(ourState.Get(), &coreState);
}

void Direct3D11Graphics::restoreCoreState() {
    if (!coreState) return;
    // Nothing of ours stays in use while the core draws.
    unbind();
    switcher->SwapDeviceContextState(coreState.Get(), nullptr);
    coreState.Reset();
}

Picture* Direct3D11Graphics::corePicture(unsigned width, unsigned height) {
    // As RetroArch: it's the first picture that the core left for shaders to read. A copy, for when it's shown
    // again after the core has drawn on it.
    if (!broken && width > 0 && height > 0) orStop([&] {
        ComPtr<ID3D11ShaderResourceView> view;
        context->PSGetShaderResources(0, 1, &view);
        if (!view) return;
        ComPtr<ID3D11Resource> resource;
        view->GetResource(&resource);
        ComPtr<ID3D11Texture2D> from;
        if (FAILED(resource.As(&from))) return;
        D3D11_TEXTURE2D_DESC has {};
        from->GetDesc(&has);
        D3D11_SHADER_RESOURCE_VIEW_DESC read {};
        view->GetDesc(&read);
        if (!core || core->width != width || core->height != height || coreFormat != read.Format) {
            auto made = std::make_unique<Picture11>(*this, width, height, core && core->linear, false);
            made->image = makeImage(width, height, read.Format, false);
            core = std::move(made);
            coreFormat = read.Format;
        }
        const D3D11_BOX box {0, 0, 0, std::min(width, has.Width), std::min(height, has.Height), 1};
        context->CopySubresourceRegion(core->image.texture.Get(), 0, 0, 0, 0, from.Get(), 0, &box);
    });
    return core.get();
}

} // namespace libretrodroid::direct3d
