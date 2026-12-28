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

#ifndef LIBRETRODROID_GRAPHICS_H
#define LIBRETRODROID_GRAPHICS_H

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

#include "libretro.h"

namespace libretrodroid {

// NeoBandit: the little of a graphics API that the engine and the apps draw with. Everything goes
// through it: the game's picture, its filters, the colors around it and what's written over it. Each
// API (OpenGL, Vulkan...) is one implementation, in its own folder.

/** A picture in the graphics card's memory. Its first row is the one at 0 for shaders. */
class Picture {
public:
    Picture(unsigned width, unsigned height) : width(width), height(height) {}
    virtual ~Picture() = default;
    Picture(const Picture&) = delete;
    Picture& operator=(const Picture&) = delete;

    /** All its rows, [pitch] bytes apart (see frameBytes). */
    virtual void upload(const void* rows, size_t pitch) = 0;
    /** Smooth between pixels, or the nearest one. */
    virtual void setLinear(bool linear) = 0;

    const unsigned width, height;
};

enum class PixelFormat { RGBA8, XRGB8888, RGB565 };

/**
 * The bytes of a core's picture. The last row ends with its last pixel: a core that shows part of a
 * bigger picture has no memory for the rest of it (reading it could crash).
 */
inline size_t frameBytes(unsigned width, unsigned height, size_t pitch, size_t bytesPerPixel) {
    if (width == 0 || height == 0) return 0;
    const size_t row = width * bytesPerPixel;
    return pitch * (height - 1) + (pitch < row ? pitch : row);
}

/** A program for the graphics card. The sources are in OpenGL ES 2's language. */
struct ShaderSource {
    /** The ones compiled ahead go by it (Vulkan, see vulkan/makeshaders.py). */
    std::string name;
    std::string vertex, fragment;
    /** Numbers written in the sources, for those compiled ahead. */
    std::unordered_map<std::string, std::string> constants = {};
    /** For drawMesh: each corner has a color too ("vColor"). */
    bool mesh = false;
};

class Shader {
public:
    virtual ~Shader() = default;
};

/** What shaders may read, by these names; as Vulkan passes them, in this order. */
struct ShaderValues {
    float foregroundBounds[4] = {};
    float textureSize[2] = {}, consoleSize[2] = {}, direction[2] = {};
    /** On the screen, in pixels, along the picture's own width and height. */
    float shownSize[2] = {};
    float screenDensity = 0, blendFactor = 0, opacity = 0;
};

class Graphics {
public:
    virtual ~Graphics() = default;

    /** In pixels, from the bottom left corner. */
    struct Area {
        int x = 0, y = 0;
        unsigned width = 0, height = 0;
    };

    struct Draw {
        const Shader* shader = nullptr;
        /** Six corners (two triangles) from -1 to 1, y up on the screen and down the rows on pictures. */
        const float* vertices = nullptr;
        /** The part of the picture at each corner, from 0 to 1. */
        const float* coordinates = nullptr;
        /** "texture" in the shader. */
        const Picture* picture = nullptr;
        /** "previousPass" in the shader, if it has it. */
        const Picture* previous = nullptr;
        ShaderValues values = {};
        /** Null: the screen. */
        const Picture* target = nullptr;
        /** Of the screen. */
        Area area = {};
        /** Over what is there; the picture's colors are already multiplied by its opacity. */
        bool blend = false;
    };

    /** A corner of a mesh, in pixels from the top left. */
    struct Corner {
        float x, y;
        /** Of the picture, from 0 to 1. */
        float u, v;
        /** Red in the lowest byte, then green, blue and opacity (which the others aren't multiplied by). */
        uint32_t color;
    };
    /** Triangles that share corners. */
    struct Mesh {
        const Corner* corners = nullptr;
        size_t cornerCount = 0;
        const uint16_t* indices = nullptr;
        size_t indexCount = 0;
    };
    struct MeshPart {
        const Picture* picture = nullptr;
        unsigned firstIndex = 0, indexCount = 0;
        /** Nothing is drawn out of it. */
        Area inside = {};
    };

    virtual std::unique_ptr<Picture> createPicture(unsigned width, unsigned height, PixelFormat format, bool linear) = 0;
    /** One to draw on. [mirrored]: past its edges it repeats, mirrored. */
    virtual std::unique_ptr<Picture> createTarget(unsigned width, unsigned height, bool linear, bool mirrored) = 0;
    /** Null if the driver can't build it. */
    virtual std::unique_ptr<Shader> createShader(const ShaderSource& source) = 0;

    virtual void setScreenSize(unsigned width, unsigned height) = 0;
    /** A new screen, black. */
    virtual void clearScreen() = 0;
    virtual void draw(const Draw& draw) = 0;
    /** Over the whole screen's picture. The colors of the parts' pictures are already multiplied by their opacity. */
    void drawMesh(const Mesh& mesh, const MeshPart* parts, size_t count);
    /** What the screen has now: rows of RGBA, the top one first. The area must be inside it. */
    virtual void readScreen(const Area& area, uint8_t* pixels) = 0;
    /** Shows the screen on the window, for the APIs that do it themselves (with OpenGL, the app does). */
    virtual void present() {}
    /** Instead, while the window isn't on the screen (minimized): what was drawn goes to the graphics card, or it would pile up. */
    virtual void skipPresent() {}
    /** For those: whether pictures wait for the screen. */
    virtual void setVsync(bool on) { (void) on; }
    /** The window went away (a phone's app in the background), or there's one again. Meanwhile nothing is shown. */
    virtual void setWindow(bool there) { (void) there; }
    /** The driver gave up: nothing more is drawn. */
    virtual bool isBroken() const { return false; }
    /** The most pixels that a picture can have on a side. */
    unsigned largestPicture() const { return largest; }

    /** Over the screen's picture. */
    void drawOver(const Picture& picture, const Area& area, float opacity);

    // For cores that draw with the same API.

    /** The size and buffers of what the core draws on, before it starts and when they change. */
    virtual void setCoreScreen(unsigned width, unsigned height, bool depth, bool stencil) = 0;
    /** The picture the core just finished. Null: there is none. */
    virtual Picture* corePicture(unsigned width, unsigned height) = 0;
    /** The core finished one that is neither shown nor kept. */
    virtual void skipCorePicture() {}
    virtual uintptr_t coreFramebuffer() { return 0; }
    /** What the core draws through, for the APIs that need more than a framebuffer. */
    virtual const retro_hw_render_interface* coreInterface() { return nullptr; }
    /** Before the core runs a frame. */
    virtual void startCoreFrame() {}

    /** Before and after drawing outside the core's own calls: it finds everything as it left it. */
    virtual void saveCoreState() {}
    virtual void restoreCoreState() {}

    /** The API's context is gone, and with it all that was made: nothing is freed any more. */
    virtual void contextLost() {}

protected:
    /** Before the API is gone. */
    void freeShaders() { overShader.reset(); meshShader.reset(); }
    /** [values]: with the screen's size as textureSize. */
    virtual void drawParts(const Shader& shader, const ShaderValues& values, const Mesh& mesh, const MeshPart* parts, size_t count) = 0;

    unsigned screenWidth = 0, screenHeight = 0;
    unsigned largest = 4096;

private:
    std::unique_ptr<Shader> overShader, meshShader;
};

/** For as long as it lives, the core's state is kept apart. */
class CoreStateGuard {
public:
    explicit CoreStateGuard(Graphics& graphics) : graphics(graphics) { graphics.saveCoreState(); }
    ~CoreStateGuard() { graphics.restoreCoreState(); }
    CoreStateGuard(const CoreStateGuard&) = delete;
    CoreStateGuard& operator=(const CoreStateGuard&) = delete;

private:
    Graphics& graphics;
};

/** The shaders of Graphics::drawOver and drawMesh. */
ShaderSource overShaderSource();
ShaderSource meshShaderSource();

} // namespace libretrodroid

#endif // LIBRETRODROID_GRAPHICS_H
