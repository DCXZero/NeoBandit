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

#ifndef LIBRETRODROID_DIRECT3D12GRAPHICS_H
#define LIBRETRODROID_DIRECT3D12GRAPHICS_H

// Or GCC would take the methods that return a structure in another way than Windows gives it.
#ifndef WIDL_EXPLICIT_AGGREGATE_RETURNS
#define WIDL_EXPLICIT_AGGREGATE_RETURNS
#endif
#include <d3d12.h>

#include <array>
#include <vector>

#include "../graphics.h"
#include "windowpictures.h"

namespace libretrodroid::direct3d {

/**
 * Direct3D 12, the one of the Xbox. The screen is a picture of ours, copied to the window when it's shown. Cores that
 * draw by themselves get 11 instead.
 */
class Direct3D12Graphics : public Graphics {
public:
    explicit Direct3D12Graphics(std::shared_ptr<const Direct3DWindow> window);
    ~Direct3D12Graphics() override;
    /** See direct3DCard(). */
    static std::string card(const Direct3DWindow& window);

    std::unique_ptr<Picture> createPicture(unsigned width, unsigned height, PixelFormat format, bool linear) override;
    std::unique_ptr<Picture> createTarget(unsigned width, unsigned height, bool linear, bool mirrored) override;
    std::unique_ptr<Shader> createShader(const ShaderSource& source) override;

    void setScreenSize(unsigned width, unsigned height) override;
    void clearScreen() override { screenIsNew = true; }
    void draw(const Draw& draw) override;
    void readScreen(const Area& area, uint8_t* pixels) override;
    void present() override;
    void skipPresent() override;
    void setVsync(bool on) override { vsync = on; }
    bool isBroken() const override { return broken; }

    void setCoreScreen(unsigned, unsigned, bool, bool) override {}
    Picture* corePicture(unsigned, unsigned) override { return nullptr; }

protected:
    void drawParts(const Shader& shader, const ShaderValues& values, const Mesh& mesh, const MeshPart* parts, size_t count) override;

private:
    class Picture12;
    class Shader12;

    struct Buffer {
        ComPtr<ID3D12Resource> buffer;
        uint8_t* bytes = nullptr;
        size_t size = 0;
    };
    /** What one frame uses, until the graphics card is done with it. */
    struct Frame {
        ComPtr<ID3D12CommandAllocator> memory;
        /** The fence's value once it's done; 0: nothing to wait for. */
        UINT64 done = 0;
        /** The pictures that its shaders read. */
        ComPtr<ID3D12DescriptorHeap> views;
        UINT viewsUsed = 0;
        /** Corners and pixels on their way to the graphics card. */
        Buffer data;
        size_t dataUsed = 0;
        std::vector<ComPtr<IUnknown>> garbage;
    };
    struct Image {
        ComPtr<ID3D12Resource> texture;
        /** One place, for drawing on it; null: it's only read. */
        ComPtr<ID3D12DescriptorHeap> target;
        D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON;
    };
    struct Room {
        uint8_t* bytes;
        ID3D12Resource* buffer;
        UINT64 offset;
        D3D12_GPU_VIRTUAL_ADDRESS address;
    };

    static ComPtr<ID3D12Device> makeDevice(IDXGIFactory2& factory, const Direct3DWindow& window);
    void makeFixedParts();
    ComPtr<ID3D12PipelineState> makePipeline(const Shader12& shader, bool blend);
    ComPtr<ID3D12DescriptorHeap> makeHeap(D3D12_DESCRIPTOR_HEAP_TYPE type, UINT count, bool forShaders);
    /** [start]: the color it starts with, to draw on it; null: it's only read. */
    Image makeImage(unsigned width, unsigned height, DXGI_FORMAT format, const float* start);
    Buffer makeBuffer(size_t size, bool toRead);
    /** Does [work]; its problems stop the drawing. */
    template<typename Work>
    void orStop(Work work);
    void changeScreen(unsigned width, unsigned height);

    Frame& frame() { return frames[current]; }
    /** The current frame's, ready for more. */
    ID3D12GraphicsCommandList* commands();
    /** In the current frame's data. */
    Room room(size_t size);
    /** It goes once the graphics card is done with all it has been given. */
    void discard(ComPtr<IUnknown> what) { if (what) frame().garbage.push_back(std::move(what)); }
    void turn(Image& image, D3D12_RESOURCE_STATES into);
    void startScreen();
    void drawOn(Image& image, unsigned width, unsigned height, const D3D12_VIEWPORT& viewport);
    void use(const Shader12& shader, const ShaderValues& values, ID3D12PipelineState* pipeline);
    void bind(Picture12& picture, Picture12& previous);
    /** Gives the current frame to the graphics card. */
    void submit();
    void waitFor(Frame& what);
    /** The next frame's turn, once the graphics card is done with it. */
    void nextFrame();
    void waitForAll();
    void read(const Area& area, uint8_t* pixels);
    void show();
    void logChecks();

    const std::shared_ptr<const Direct3DWindow> window;
    bool vsync;
    bool broken = false;
    ComPtr<IDXGIFactory2> factory;
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12Fence> fence;
    UINT64 lastDone = 0;
    HANDLE fenceEvent = nullptr;
    bool takesRgb565 = false;

    ComPtr<ID3D12RootSignature> root;
    /** Pixelated or smooth, past the edges the last pixel or mirrored: each pair of them, for the two pictures. */
    ComPtr<ID3D12DescriptorHeap> samplers;
    UINT viewSize = 0, samplerSize = 0;

    std::array<Frame, 2> frames;
    size_t current = 0;
    bool recording = false;

    Image screen;
    bool screenIsNew = true;
    WindowPictures shown;
};

} // namespace libretrodroid::direct3d

#endif // LIBRETRODROID_DIRECT3D12GRAPHICS_H
