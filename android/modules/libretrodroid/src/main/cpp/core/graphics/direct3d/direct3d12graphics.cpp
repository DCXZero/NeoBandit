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

#include "direct3d12graphics.h"

#include <d3d12sdklayers.h>
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "log.h"

namespace libretrodroid::direct3d {

static constexpr D3D12_RESOURCE_STATES READ = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, DRAWN_ON = D3D12_RESOURCE_STATE_RENDER_TARGET;
static constexpr D3D12_RESOURCE_STATES COPIED_FROM = D3D12_RESOURCE_STATE_COPY_SOURCE, COPIED_TO = D3D12_RESOURCE_STATE_COPY_DEST;
/** What the shaders read, by its place in the root signature. */
enum Parameter : UINT { VALUES, CONSTANTS, VIEWS, SAMPLERS };
static constexpr UINT MOST_CONSTANTS = 12;
static constexpr UINT VIEWS_PER_HEAP = 512;
static constexpr UINT PITCH = D3D12_TEXTURE_DATA_PITCH_ALIGNMENT;

/** What pictures to draw on start as. */
static constexpr float NOTHING[4] = {0, 0, 0, 0}, BLACK[4] = {0, 0, 0, 1};

static constexpr UINT64 aligned(UINT64 size, UINT64 to) { return (size + to - 1) / to * to; }

template<typename Work>
void Direct3D12Graphics::orStop(Work work) {
    try {
        work();
    } catch (const std::exception& problem) {
        LOGE("%s", problem.what());
        if (const auto why = device->GetDeviceRemovedReason(); why != S_OK) LOGE("The graphics card's driver stopped (error %08lx)", static_cast<unsigned long>(why));
        broken = true;
    }
}

// Pictures and shaders

class Direct3D12Graphics::Picture12 : public Picture {
public:
    Picture12(Direct3D12Graphics& owner, unsigned width, unsigned height, bool linear, bool mirrored)
        : Picture(width, height), linear(linear), mirrored(mirrored), owner(owner) {}
    ~Picture12() override {
        owner.discard(image.texture);
        owner.discard(image.target);
    }

    void upload(const void* rows, size_t pitch) override {
        if (image.texture && !owner.isBroken()) owner.orStop([&] { copyRows(static_cast<const uint8_t*>(rows), pitch); });
    }

    void copyRows(const uint8_t* rows, size_t pitch) {
        const auto row = size_t(aligned(UINT64(width) * (half && !widened ? 2 : 4), PITCH));
        const auto to = owner.room(row * height);
        for (unsigned y = 0; y < height; y++) copyRow(to.bytes + y * row, rows + y * pitch, width, half, widened);
        D3D12_TEXTURE_COPY_LOCATION from {to.buffer, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, {}}, into {image.texture.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, {}};
        from.PlacedFootprint = {to.offset, {image.texture->GetDesc().Format, width, height, 1, UINT(row)}};
        into.SubresourceIndex = 0;
        auto* commands = owner.commands();
        owner.turn(image, COPIED_TO);
        commands->CopyTextureRegion(&into, 0, 0, 0, &from, nullptr);
    }

    void setLinear(bool value) override { linear = value; }

    Image image;
    bool linear;
    const bool mirrored;
    /** See copyRow(). */
    bool half = false, widened = false;

private:
    Direct3D12Graphics& owner;
};

class Direct3D12Graphics::Shader12 : public Shader {
public:
    Shader12(Direct3D12Graphics& owner, const CompiledShader& code, bool mesh, std::vector<uint32_t> constants)
        : code(code), mesh(mesh), constants(std::move(constants)), owner(owner) {}
    ~Shader12() override { for (auto& each : pipelines) owner.discard(each); }

    const CompiledShader& code;
    /** Its corners are drawMesh's. */
    const bool mesh;
    const std::vector<uint32_t> constants;
    /** Opaque, and blended with what's there: the second is made when it's needed. */
    mutable ComPtr<ID3D12PipelineState> pipelines[2];

private:
    Direct3D12Graphics& owner;
};

std::unique_ptr<Shader> Direct3D12Graphics::createShader(const ShaderSource& source) {
    const auto* code = findShader(source.name);
    if (code == nullptr) {
        LOGE("No compiled shader %s: run makeshaders.py", source.name.c_str());
        return nullptr;
    }
    try {
        auto shader = std::make_unique<Shader12>(*this, *code, source.mesh, code->bitsOf(source.constants));
        if (shader->constants.size() > MOST_CONSTANTS) throw std::runtime_error("more constants than there is room for");
        // Now, to know whether the driver takes it.
        shader->pipelines[source.mesh] = makePipeline(*shader, source.mesh);
        return shader;
    } catch (const std::exception& problem) {
        LOGE("The shader %s: %s", source.name.c_str(), problem.what());
        return nullptr;
    }
}

ComPtr<ID3D12PipelineState> Direct3D12Graphics::makePipeline(const Shader12& shader, bool blend) {
    constexpr auto PER_CORNER = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA;
    // The positions, then the coordinates.
    static constexpr D3D12_INPUT_ELEMENT_DESC APART[] = {
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, PER_CORNER, 0},
        {"TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 1, 0, PER_CORNER, 0},
    };
    static constexpr D3D12_INPUT_ELEMENT_DESC OF_CORNER[] = {
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Corner, x), PER_CORNER, 0},
        {"TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Corner, u), PER_CORNER, 0},
        {"TEXCOORD", 2, DXGI_FORMAT_R8G8B8A8_UNORM, 0, offsetof(Corner, color), PER_CORNER, 0},
    };
    D3D12_GRAPHICS_PIPELINE_STATE_DESC about {};
    about.pRootSignature = root.Get();
    about.VS = {shader.code.vertex, shader.code.vertexSize};
    about.PS = {shader.code.fragment, shader.code.fragmentSize};
    auto& mix = about.BlendState.RenderTarget[0];
    mix.BlendEnable = blend;
    mix.SrcBlend = D3D12_BLEND_ONE;
    mix.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    // The window itself stays opaque.
    mix.SrcBlendAlpha = D3D12_BLEND_ZERO;
    mix.DestBlendAlpha = D3D12_BLEND_ONE;
    mix.BlendOp = mix.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    mix.LogicOp = D3D12_LOGIC_OP_NOOP;
    mix.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    about.SampleMask = UINT_MAX;
    about.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    about.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    about.RasterizerState.DepthClipEnable = TRUE;
    about.InputLayout = shader.mesh ? D3D12_INPUT_LAYOUT_DESC {OF_CORNER, UINT(std::size(OF_CORNER))} : D3D12_INPUT_LAYOUT_DESC {APART, UINT(std::size(APART))};
    about.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    about.NumRenderTargets = 1;
    about.RTVFormats[0] = WindowPictures::FORMAT;
    about.SampleDesc.Count = 1;
    ComPtr<ID3D12PipelineState> made;
    check(device->CreateGraphicsPipelineState(&about, IID_PPV_ARGS(&made)), "the driver refused a shader");
    return made;
}

Direct3D12Graphics::Image Direct3D12Graphics::makeImage(unsigned width, unsigned height, DXGI_FORMAT format, const float* start) {
    if (std::max(width, height) > largest) throw std::runtime_error("The graphics card has no pictures of " + std::to_string(width) + "x" + std::to_string(height));
    const bool target = start != nullptr;
    Image made;
    made.state = target ? DRAWN_ON : COPIED_TO;
    D3D12_HEAP_PROPERTIES memory {};
    memory.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC about {};
    about.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    about.Width = width;
    about.Height = height;
    about.DepthOrArraySize = about.MipLevels = 1;
    about.Format = format;
    about.SampleDesc.Count = 1;
    about.Flags = target ? D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET : D3D12_RESOURCE_FLAG_NONE;
    // The driver clears faster with the color that it knows.
    D3D12_CLEAR_VALUE cleared {};
    cleared.Format = format;
    if (target) std::copy_n(start, 4, cleared.Color);
    check(device->CreateCommittedResource(&memory, D3D12_HEAP_FLAG_NONE, &about, made.state, target ? &cleared : nullptr, IID_PPV_ARGS(&made.texture)), "no memory for a picture");
    if (target) {
        made.target = makeHeap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1, false);
        device->CreateRenderTargetView(made.texture.Get(), nullptr, made.target->GetCPUDescriptorHandleForHeapStart());
    }
    return made;
}

std::unique_ptr<Picture> Direct3D12Graphics::createPicture(unsigned width, unsigned height, PixelFormat format, bool linear) {
    auto picture = std::make_unique<Picture12>(*this, width, height, linear, false);
    picture->half = format == PixelFormat::RGB565;
    picture->widened = picture->half && !takesRgb565;
    if (!broken) orStop([&] {
        picture->image = makeImage(width, height,
            format == PixelFormat::RGB565 && takesRgb565 ? DXGI_FORMAT_B5G6R5_UNORM : format == PixelFormat::XRGB8888 ? DXGI_FORMAT_B8G8R8A8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM, nullptr);
    });
    return picture;
}

std::unique_ptr<Picture> Direct3D12Graphics::createTarget(unsigned width, unsigned height, bool linear, bool mirrored) {
    auto picture = std::make_unique<Picture12>(*this, width, height, linear, mirrored);
    if (!broken) orStop([&] {
        picture->image = makeImage(width, height, WindowPictures::FORMAT, NOTHING);
        // One may be read before it's drawn on (the colors around the game mix with those before).
        commands()->ClearRenderTargetView(picture->image.target->GetCPUDescriptorHandleForHeapStart(), NOTHING, 0, nullptr);
    });
    return picture;
}

// Its start and end

ComPtr<ID3D12Device> Direct3D12Graphics::makeDevice(IDXGIFactory2& factory, const Direct3DWindow& window) {
    static const auto create = systemFunction<PFN_D3D12_CREATE_DEVICE>(L"d3d12.dll", "D3D12CreateDevice");
    // Once: turned on again, it would take away the devices that there are.
    static bool checking = false;
    if (window.checked && !std::exchange(checking, true)) {
        ComPtr<ID3D12Debug> checks;
        const auto get = systemFunction<PFN_D3D12_GET_DEBUG_INTERFACE>(L"d3d12.dll", "D3D12GetDebugInterface");
        if (SUCCEEDED(get(IID_PPV_ARGS(&checks)))) checks->EnableDebugLayer();
    }
    const auto adapter = chooseAdapter(factory, window.card, window.savesPower);
    ComPtr<ID3D12Device> made;
    auto result = create(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&made));
    if (FAILED(result)) {
        ComPtr<IDXGIFactory4> newer;
        ComPtr<IDXGIAdapter1> processor;
        if (SUCCEEDED(factory.QueryInterface(IID_PPV_ARGS(&newer))) && SUCCEEDED(newer->EnumWarpAdapter(IID_PPV_ARGS(&processor)))) {
            result = create(processor.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&made));
        }
    }
    check(result, "no graphics card to draw with");
    return made;
}

/** Of the card that it was made on, which isn't always the one asked for. */
static std::string nameOf(IDXGIFactory2& factory, ID3D12Device& device) {
    ComPtr<IDXGIFactory4> newer;
    ComPtr<IDXGIAdapter1> adapter;
    if (FAILED(factory.QueryInterface(IID_PPV_ARGS(&newer))) || FAILED(newer->EnumAdapterByLuid(device.GetAdapterLuid(), IID_PPV_ARGS(&adapter)))) return "?";
    return nameOf(*adapter.Get());
}

std::string Direct3D12Graphics::card(const Direct3DWindow& window) {
    const auto factory = createFactory();
    return nameOf(*factory.Get(), *makeDevice(*factory.Get(), window).Get());
}

Direct3D12Graphics::Direct3D12Graphics(std::shared_ptr<const Direct3DWindow> window)
    : window(std::move(window)), vsync(this->window->vsync), factory(createFactory(this->window->checked)), device(makeDevice(*factory.Get(), *this->window)) {
    LOGI("Direct3D 12 on %s", nameOf(*factory.Get(), *device.Get()).c_str());
    largest = D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION;
    D3D12_FEATURE_DATA_FORMAT_SUPPORT rgb565 {DXGI_FORMAT_B5G6R5_UNORM, D3D12_FORMAT_SUPPORT1_NONE, D3D12_FORMAT_SUPPORT2_NONE};
    takesRgb565 = SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT, &rgb565, sizeof(rgb565))) && (rgb565.Support1 & D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE) != 0;
    makeFixedParts();
    changeScreen(1, 1);
}

Direct3D12Graphics::~Direct3D12Graphics() {
    freeShaders();
    waitForAll();
    if (fenceEvent != nullptr) CloseHandle(fenceEvent);
    logChecks();
}

ComPtr<ID3D12DescriptorHeap> Direct3D12Graphics::makeHeap(D3D12_DESCRIPTOR_HEAP_TYPE type, UINT count, bool forShaders) {
    const D3D12_DESCRIPTOR_HEAP_DESC about {type, count, forShaders ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0};
    ComPtr<ID3D12DescriptorHeap> made;
    check(device->CreateDescriptorHeap(&about, IID_PPV_ARGS(&made)), "no descriptors");
    return made;
}

void Direct3D12Graphics::makeFixedParts() {
    D3D12_COMMAND_QUEUE_DESC work {};
    work.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    check(device->CreateCommandQueue(&work, IID_PPV_ARGS(&queue)), "no queue");
    for (auto& each : frames) {
        check(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&each.memory)), "no memory for commands");
        each.views = makeHeap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, VIEWS_PER_HEAP, true);
    }
    check(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, frames[0].memory.Get(), nullptr, IID_PPV_ARGS(&list)), "no commands");
    check(list->Close(), "no commands");
    check(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)), "no fence");
    fenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (fenceEvent == nullptr) throw std::runtime_error("Direct3D: no event");

    // As makeshaders.py numbers what they read.
    static constexpr D3D12_DESCRIPTOR_RANGE PICTURES {D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 2, 0, 0, 0}, HOW {D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER, 2, 0, 0, 0};
    D3D12_ROOT_PARAMETER parameters[4] {};
    for (const auto& [which, count] : {std::pair(VALUES, UINT(sizeof(ShaderValues) / sizeof(float))), std::pair(CONSTANTS, MOST_CONSTANTS)}) {
        parameters[which].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        parameters[which].Constants = {which, 0, count};
    }
    for (const auto& [which, range] : {std::pair(VIEWS, &PICTURES), std::pair(SAMPLERS, &HOW)}) {
        parameters[which].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        parameters[which].DescriptorTable = {1, range};
        parameters[which].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    }
    const D3D12_ROOT_SIGNATURE_DESC about {UINT(std::size(parameters)), parameters, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT};
    static const auto serialize = systemFunction<HRESULT(WINAPI*)(const D3D12_ROOT_SIGNATURE_DESC*, D3D_ROOT_SIGNATURE_VERSION, ID3DBlob**, ID3DBlob**)>(
        L"d3d12.dll", "D3D12SerializeRootSignature");
    ComPtr<ID3DBlob> bytes, problem;
    check(serialize(&about, D3D_ROOT_SIGNATURE_VERSION_1, &bytes, &problem), "no root signature");
    check(device->CreateRootSignature(0, bytes->GetBufferPointer(), bytes->GetBufferSize(), IID_PPV_ARGS(&root)), "no root signature");

    viewSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    samplerSize = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
    samplers = makeHeap(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER, 32, true);
    auto place = samplers->GetCPUDescriptorHandleForHeapStart();
    const auto add = [&](int kind) {
        D3D12_SAMPLER_DESC how {};
        how.Filter = (kind & 2) != 0 ? D3D12_FILTER_MIN_MAG_MIP_LINEAR : D3D12_FILTER_MIN_MAG_MIP_POINT;
        how.AddressU = how.AddressV = how.AddressW = (kind & 1) != 0 ? D3D12_TEXTURE_ADDRESS_MODE_MIRROR : D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        how.MaxAnisotropy = 1;
        how.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
        how.MaxLOD = D3D12_FLOAT32_MAX;
        device->CreateSampler(&how, place);
        place.ptr += samplerSize;
    };
    for (int pair = 0; pair < 16; pair++) {
        add(pair >> 2);
        add(pair & 3);
    }
}

// Memory

Direct3D12Graphics::Buffer Direct3D12Graphics::makeBuffer(size_t size, bool toRead) {
    Buffer made;
    made.size = size;
    D3D12_HEAP_PROPERTIES memory {};
    memory.Type = toRead ? D3D12_HEAP_TYPE_READBACK : D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC about {};
    about.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    about.Width = size;
    about.Height = about.DepthOrArraySize = about.MipLevels = 1;
    about.SampleDesc.Count = 1;
    about.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    check(device->CreateCommittedResource(&memory, D3D12_HEAP_FLAG_NONE, &about, toRead ? COPIED_TO : D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&made.buffer)),
          "no memory for a buffer");
    if (toRead) return made;
    // Only written.
    constexpr D3D12_RANGE NONE {0, 0};
    void* bytes = nullptr;
    check(made.buffer->Map(0, &NONE, &bytes), "no way into a buffer");
    made.bytes = static_cast<uint8_t*>(bytes);
    return made;
}

Direct3D12Graphics::Room Direct3D12Graphics::room(size_t size) {
    auto& now = frame();
    if (now.dataUsed + size > now.data.size) {
        // What's already in the old one is still needed.
        auto bigger = makeBuffer(std::max({now.data.size * 2, size, size_t(1) << 16}), false);
        discard(now.data.buffer);
        now.data = std::move(bigger);
        now.dataUsed = 0;
    }
    const auto offset = now.dataUsed;
    // Where pixels can start.
    now.dataUsed = size_t(aligned(offset + size, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT));
    return {now.data.bytes + offset, now.data.buffer.Get(), offset, now.data.buffer->GetGPUVirtualAddress() + offset};
}

// Drawing

ID3D12GraphicsCommandList* Direct3D12Graphics::commands() {
    if (!recording) {
        check(list->Reset(frame().memory.Get(), nullptr), "no commands");
        recording = true;
        list->SetGraphicsRootSignature(root.Get());
        ID3D12DescriptorHeap* const heaps[] = {frame().views.Get(), samplers.Get()};
        list->SetDescriptorHeaps(2, heaps);
        list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    }
    return list.Get();
}

static void turnInto(ID3D12GraphicsCommandList& list, ID3D12Resource* texture, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER barrier {};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition = {texture, 0, before, after};
    list.ResourceBarrier(1, &barrier);
}

void Direct3D12Graphics::turn(Image& image, D3D12_RESOURCE_STATES into) {
    if (image.state == into) return;
    turnInto(*commands(), image.texture.Get(), image.state, into);
    image.state = into;
}

void Direct3D12Graphics::setScreenSize(unsigned width, unsigned height) {
    if (!broken) orStop([&] { changeScreen(width, height); });
}

void Direct3D12Graphics::changeScreen(unsigned width, unsigned height) {
    width = std::max(width, 1u);
    height = std::max(height, 1u);
    if (width == screenWidth && height == screenHeight) return;
    auto made = makeImage(width, height, WindowPictures::FORMAT, BLACK);
    discard(screen.texture);
    discard(screen.target);
    screen = std::move(made);
    screenWidth = width;
    screenHeight = height;
    screenIsNew = true;
}

void Direct3D12Graphics::startScreen() {
    if (!std::exchange(screenIsNew, false)) return;
    turn(screen, DRAWN_ON);
    commands()->ClearRenderTargetView(screen.target->GetCPUDescriptorHandleForHeapStart(), BLACK, 0, nullptr);
}

void Direct3D12Graphics::drawOn(Image& image, unsigned width, unsigned height, const D3D12_VIEWPORT& viewport) {
    turn(image, DRAWN_ON);
    auto* commands = this->commands();
    const auto target = image.target->GetCPUDescriptorHandleForHeapStart();
    commands->OMSetRenderTargets(1, &target, FALSE, nullptr);
    commands->RSSetViewports(1, &viewport);
    const D3D12_RECT whole {0, 0, LONG(width), LONG(height)};
    commands->RSSetScissorRects(1, &whole);
}

void Direct3D12Graphics::use(const Shader12& shader, const ShaderValues& values, ID3D12PipelineState* pipeline) {
    auto* commands = this->commands();
    commands->SetPipelineState(pipeline);
    commands->SetGraphicsRoot32BitConstants(VALUES, sizeof(values) / sizeof(float), &values, 0);
    if (!shader.constants.empty()) commands->SetGraphicsRoot32BitConstants(CONSTANTS, UINT(shader.constants.size()), shader.constants.data(), 0);
}

void Direct3D12Graphics::bind(Picture12& picture, Picture12& previous) {
    turn(picture.image, READ);
    turn(previous.image, READ);
    auto* commands = this->commands();
    auto& now = frame();
    if (now.viewsUsed + 2 > VIEWS_PER_HEAP) {
        auto more = makeHeap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, VIEWS_PER_HEAP, true);
        discard(now.views);
        now.views = std::move(more);
        now.viewsUsed = 0;
        ID3D12DescriptorHeap* const heaps[] = {now.views.Get(), samplers.Get()};
        commands->SetDescriptorHeaps(2, heaps);
    }
    auto place = now.views->GetCPUDescriptorHandleForHeapStart();
    auto forShaders = now.views->GetGPUDescriptorHandleForHeapStart();
    place.ptr += SIZE_T(now.viewsUsed) * viewSize;
    forShaders.ptr += UINT64(now.viewsUsed) * viewSize;
    now.viewsUsed += 2;
    for (const auto* each : {&picture, &previous}) {
        device->CreateShaderResourceView(each->image.texture.Get(), nullptr, place);
        place.ptr += viewSize;
    }
    commands->SetGraphicsRootDescriptorTable(VIEWS, forShaders);
    const auto kind = [](const Picture12& each) { return UINT(each.linear ? 2 : 0) + (each.mirrored ? 1 : 0); };
    auto how = samplers->GetGPUDescriptorHandleForHeapStart();
    how.ptr += UINT64(2 * (kind(picture) * 4 + kind(previous))) * samplerSize;
    commands->SetGraphicsRootDescriptorTable(SAMPLERS, how);
}

void Direct3D12Graphics::draw(const Draw& draw) {
    // Only their state changes, which nobody else sees.
    auto* picture = const_cast<Picture12*>(static_cast<const Picture12*>(draw.picture));
    auto* previous = draw.previous != nullptr ? const_cast<Picture12*>(static_cast<const Picture12*>(draw.previous)) : picture;
    auto* target = const_cast<Picture12*>(static_cast<const Picture12*>(draw.target));
    if (broken || !picture->image.texture) return;
    orStop([&] {
        const auto& shader = static_cast<const Shader12&>(*draw.shader);
        auto& pipeline = shader.pipelines[draw.blend];
        if (!pipeline) pipeline = makePipeline(shader, draw.blend);

        // The corners. Direct3D's 1 is the first row, on the screen the top one.
        constexpr UINT HALF = 12 * sizeof(float), STRIDE = 2 * sizeof(float);
        const auto corners = room(2 * HALF);
        float places[12];
        std::copy_n(draw.vertices, 12, places);
        if (target != nullptr) for (int i = 1; i < 12; i += 2) places[i] = -places[i];
        std::memcpy(corners.bytes, places, HALF);
        std::memcpy(corners.bytes + HALF, draw.coordinates, HALF);

        if (target == nullptr) startScreen();
        const auto& area = draw.area;
        if (target == nullptr && (area.width == 0 || area.height == 0)) return;
        // Before the target's turn: one can't change while it's drawn on.
        bind(*picture, *previous);
        if (target != nullptr) {
            drawOn(target->image, target->width, target->height, {0, 0, float(target->width), float(target->height), 0, 1});
        } else {
            drawOn(screen, screenWidth, screenHeight,
                   {float(area.x), float(int(screenHeight) - area.y - int(area.height)), float(area.width), float(area.height), 0, 1});
        }
        use(shader, draw.values, pipeline.Get());
        const D3D12_VERTEX_BUFFER_VIEW views[] = {{corners.address, HALF, STRIDE}, {corners.address + HALF, HALF, STRIDE}};
        auto* commands = this->commands();
        commands->IASetVertexBuffers(0, 2, views);
        commands->DrawInstanced(6, 1, 0, 0);
    });
}

void Direct3D12Graphics::drawParts(const Shader& given, const ShaderValues& values, const Mesh& mesh, const MeshPart* parts, size_t count) {
    if (!broken) orStop([&] {
        const auto& shader = static_cast<const Shader12&>(given);
        // Together: more room may be in another buffer.
        const size_t cornersSize = mesh.cornerCount * sizeof(Corner), indicesSize = mesh.indexCount * sizeof(uint16_t);
        const auto data = room(cornersSize + indicesSize);
        std::memcpy(data.bytes, mesh.corners, cornersSize);
        std::memcpy(data.bytes + cornersSize, mesh.indices, indicesSize);
        startScreen();
        drawOn(screen, screenWidth, screenHeight, {0, 0, float(screenWidth), float(screenHeight), 0, 1});
        use(shader, values, shader.pipelines[1].Get());
        const D3D12_VERTEX_BUFFER_VIEW corners {data.address, UINT(cornersSize), sizeof(Corner)};
        const D3D12_INDEX_BUFFER_VIEW indices {data.address + cornersSize, UINT(indicesSize), DXGI_FORMAT_R16_UINT};
        auto* commands = this->commands();
        commands->IASetVertexBuffers(0, 1, &corners);
        commands->IASetIndexBuffer(&indices);
        const Picture* bound = nullptr;
        for (size_t i = 0; i < count; i++) {
            const auto& part = parts[i];
            auto* picture = const_cast<Picture12*>(static_cast<const Picture12*>(part.picture));
            if (!picture->image.texture) continue;
            const LONG bottom = LONG(screenHeight) - part.inside.y;
            const D3D12_RECT inside {part.inside.x, bottom - LONG(part.inside.height), part.inside.x + LONG(part.inside.width), bottom};
            if (inside.right <= inside.left || inside.bottom <= inside.top) continue;
            if (std::exchange(bound, picture) != picture) bind(*picture, *picture);
            commands->RSSetScissorRects(1, &inside);
            commands->DrawIndexedInstanced(part.indexCount, 1, part.firstIndex, 0, 0);
        }
    });
}

void Direct3D12Graphics::submit() {
    commands();
    recording = false;
    check(list->Close(), "wrong commands");
    ID3D12CommandList* const lists[] = {list.Get()};
    queue->ExecuteCommandLists(1, lists);
    check(queue->Signal(fence.Get(), ++lastDone), "no fence");
    frame().done = lastDone;
}

void Direct3D12Graphics::waitFor(Frame& what) {
    if (what.done != 0 && fence->GetCompletedValue() < what.done) {
        check(fence->SetEventOnCompletion(what.done, fenceEvent), "no fence");
        WaitForSingleObject(fenceEvent, INFINITE);
    }
    what.done = 0;
    // Its fences are all done when the driver stops.
    check(device->GetDeviceRemovedReason(), "it stopped working");
}

void Direct3D12Graphics::nextFrame() {
    current = (current + 1) % frames.size();
    auto& next = frame();
    waitFor(next);
    check(next.memory->Reset(), "no commands");
    next.viewsUsed = 0;
    next.dataUsed = 0;
    next.garbage.clear();
}

/** Also when it's broken. */
void Direct3D12Graphics::waitForAll() {
    if (!queue || !fence || fenceEvent == nullptr) return;
    if (SUCCEEDED(queue->Signal(fence.Get(), ++lastDone)) && fence->GetCompletedValue() < lastDone && SUCCEEDED(fence->SetEventOnCompletion(lastDone, fenceEvent))) {
        WaitForSingleObject(fenceEvent, INFINITE);
    }
}

void Direct3D12Graphics::readScreen(const Area& area, uint8_t* pixels) {
    // Black, if it can't.
    std::memset(pixels, 0, size_t(area.width) * area.height * 4);
    if (!broken && area.width > 0 && area.height > 0) orStop([&] { read(area, pixels); });
}

void Direct3D12Graphics::read(const Area& area, uint8_t* pixels) {
    const auto row = size_t(aligned(UINT64(area.width) * 4, PITCH));
    const auto copy = makeBuffer(row * area.height, true);
    startScreen();
    turn(screen, COPIED_FROM);
    D3D12_TEXTURE_COPY_LOCATION from {screen.texture.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, {}}, into {copy.buffer.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, {}};
    from.SubresourceIndex = 0;
    into.PlacedFootprint = {0, {WindowPictures::FORMAT, area.width, area.height, 1, UINT(row)}};
    const auto top = UINT(int(screenHeight) - area.y - int(area.height)), left = UINT(area.x);
    const D3D12_BOX box {left, top, 0, left + area.width, top + area.height, 1};
    commands()->CopyTextureRegion(&into, 0, 0, 0, &from, &box);
    submit();
    waitFor(frame());
    const D3D12_RANGE all {0, row * area.height};
    void* bytes = nullptr;
    check(copy.buffer->Map(0, &all, &bytes), "no way into a picture");
    for (unsigned y = 0; y < area.height; y++) std::memcpy(pixels + size_t(y) * area.width * 4, static_cast<const uint8_t*>(bytes) + y * row, size_t(area.width) * 4);
    constexpr D3D12_RANGE NONE {0, 0};
    copy.buffer->Unmap(0, &NONE);
    nextFrame();
}

// The window

void Direct3D12Graphics::present() {
    if (!broken) orStop([this] { show(); });
}

void Direct3D12Graphics::skipPresent() {
    if (!broken && recording) orStop([this] {
        submit();
        nextFrame();
    });
}

void Direct3D12Graphics::show() {
    startScreen();
    HRESULT result = S_OK;
    if (window->window != nullptr) {
        if (!shown.chain) {
            shown.make(*factory.Get(), queue.Get(), static_cast<HWND>(window->window), screenWidth, screenHeight);
        } else if (!shown.fits(screenWidth, screenHeight)) {
            // The graphics card may still be copying to the old ones.
            waitForAll();
            shown.resize(screenWidth, screenHeight);
        }
        ComPtr<ID3D12Resource> next;
        check(shown.chain->GetBuffer(shown.chain->GetCurrentBackBufferIndex(), IID_PPV_ARGS(&next)), "no picture of the window");
        turn(screen, COPIED_FROM);
        auto* commands = this->commands();
        turnInto(*commands, next.Get(), D3D12_RESOURCE_STATE_PRESENT, COPIED_TO);
        commands->CopyResource(next.Get(), screen.texture.Get());
        turnInto(*commands, next.Get(), COPIED_TO, D3D12_RESOURCE_STATE_PRESENT);
    }
    submit();
    if (shown.chain) result = shown.show(vsync);
    nextFrame();
    check(result, "the window can't show a picture");
    logChecks();
}

void Direct3D12Graphics::logChecks() {
    ComPtr<ID3D12InfoQueue> messages;
    if (!window->checked || FAILED(device.As(&messages))) return;
    for (UINT64 i = 0; i < messages->GetNumStoredMessages(); i++) {
        SIZE_T size = 0;
        messages->GetMessage(i, nullptr, &size);
        std::vector<uint8_t> bytes(size);
        auto* message = reinterpret_cast<D3D12_MESSAGE*>(bytes.data());
        if (SUCCEEDED(messages->GetMessage(i, message, &size)) && message->Severity <= D3D12_MESSAGE_SEVERITY_WARNING) LOGE("Direct3D check: %s", message->pDescription);
    }
    messages->ClearStoredMessages();
}

} // namespace libretrodroid::direct3d
