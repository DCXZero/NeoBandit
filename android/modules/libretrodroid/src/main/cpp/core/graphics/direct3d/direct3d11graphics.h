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

#ifndef LIBRETRODROID_DIRECT3D11GRAPHICS_H
#define LIBRETRODROID_DIRECT3D11GRAPHICS_H

#include <d3d11_1.h>
#define HAVE_D3D11
#include "libretro_d3d.h"

#include "../graphics.h"
#include "windowpictures.h"

namespace libretrodroid::direct3d {

/**
 * Direct3D 11, for the computers whose drivers for OpenGL and Vulkan are bad: Windows itself needs this one, and has
 * one that draws with the processor. The screen is a picture of ours, copied to the window when it's shown.
 */
class Direct3D11Graphics : public Graphics {
public:
    /** [forCore]: it draws with it too. */
    Direct3D11Graphics(std::shared_ptr<const Direct3DWindow> window, bool forCore);
    ~Direct3D11Graphics() override;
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
    Picture* corePicture(unsigned width, unsigned height) override;
    const retro_hw_render_interface* coreInterface() override;
    void saveCoreState() override;
    void restoreCoreState() override;

protected:
    void drawParts(const Shader& shader, const ShaderValues& values, const Mesh& mesh, const MeshPart* parts, size_t count) override;

private:
    class Picture11;
    class Shader11;
    /** What is written for each drawing. */
    struct Buffer {
        ComPtr<ID3D11Buffer> buffer;
        size_t size = 0;
    };
    struct Image {
        ComPtr<ID3D11Texture2D> texture;
        ComPtr<ID3D11ShaderResourceView> view;
        ComPtr<ID3D11RenderTargetView> target;
    };

    static ComPtr<ID3D11Device> makeDevice(IDXGIFactory2& factory, const Direct3DWindow& window);
    void makeFixedParts();
    Image makeImage(unsigned width, unsigned height, DXGI_FORMAT format, bool target);
    /** Does [work]; its problems stop the drawing instead of going on into the core's own calls. */
    template<typename Work>
    void orStop(Work work);
    void changeScreen(unsigned width, unsigned height);
    /** [data] in [buffer], for what is drawn next. Bigger, if it doesn't fit. */
    void write(Buffer& buffer, D3D11_BIND_FLAG use, const void* data, size_t size);
    void startScreen();
    void drawOn(ID3D11RenderTargetView* target, unsigned width, unsigned height, const D3D11_VIEWPORT& viewport);
    void use(const Shader11& shader, const ShaderValues& values, bool blend);
    void bind(const Picture11& picture, const Picture11& previous);
    /** With nothing drawn, for the pictures that it would leave in use. */
    void unbind();
    void show();
    void logChecks();

    const std::shared_ptr<const Direct3DWindow> window;
    bool vsync;
    bool broken = false;
    ComPtr<IDXGIFactory2> factory;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    bool takesRgb565 = false;

    /** Pixelated or smooth; past the edges the last pixel or mirrored. */
    ComPtr<ID3D11SamplerState> samplers[2][2];
    ComPtr<ID3D11BlendState> over;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11DepthStencilState> noDepth;
    Buffer corners, indices, shaderValues;

    Image screen;
    bool screenIsNew = true;
    WindowPictures shown;
    /** Tells when what the last skipPresent() gave to the graphics card is done. */
    ComPtr<ID3D11Query> skipped;

    // Of a core that draws with it.
    retro_hw_render_interface_d3d11 forCores {};
    ComPtr<ID3D11DeviceContext1> switcher;
    ComPtr<ID3DDeviceContextState> ourState, coreState;
    std::unique_ptr<Picture11> core;
    DXGI_FORMAT coreFormat = DXGI_FORMAT_UNKNOWN;
};

} // namespace libretrodroid::direct3d

#endif // LIBRETRODROID_DIRECT3D11GRAPHICS_H
