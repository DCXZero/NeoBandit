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

#ifndef LIBRETRODROID_GLGRAPHICS_H
#define LIBRETRODROID_GLGRAPHICS_H

#include <optional>

#include "../graphics.h"
#include "gl.h"

namespace libretrodroid {

/** OpenGL ES 2 and 3, and desktop OpenGL. The screen is framebuffer 0 of the thread's context. */
class GlGraphics : public Graphics {
public:
    explicit GlGraphics(int version);
    ~GlGraphics() override;

    std::unique_ptr<Picture> createPicture(unsigned width, unsigned height, PixelFormat format, bool linear) override;
    std::unique_ptr<Picture> createTarget(unsigned width, unsigned height, bool linear, bool mirrored) override;
    std::unique_ptr<Shader> createShader(const ShaderSource& source) override;

    void setScreenSize(unsigned width, unsigned height) override;
    void clearScreen() override;
    void draw(const Draw& draw) override;
    void readScreen(const Area& area, uint8_t* pixels) override;

    void setCoreScreen(unsigned width, unsigned height, bool depth, bool stencil) override;
    Picture* corePicture(unsigned width, unsigned height) override;
    uintptr_t coreFramebuffer() override;

    void saveCoreState() override;
    void restoreCoreState() override;
    void contextLost() override { lost = true; }

protected:
    void drawParts(const Shader& shader, const ShaderValues& values, const Mesh& mesh, const MeshPart* parts, size_t count) override;

private:
    class GlPicture;
    class GlShader;
    struct CoreState;

    void setCorners(const Draw& draw);
    void makeCoreScreen();

    const int version;
    bool lost = false;

    /** What a core draws on: its framebuffer keeps its id for good (see setCoreScreen). */
    std::unique_ptr<GlPicture> core;
    GLuint coreBuffer = 0, coreDepth = 0;
    unsigned coreWidth = 0, coreHeight = 0;
    bool useDepth = false, useStencil = false, coreChanged = false;

    std::unique_ptr<CoreState> coreState;
#ifdef LEMUROID_DESKTOP_GL
    // Of our own: "core" contexts don't draw from the app's memory, and what the core left in its own
    // stays as it was.
    GLuint vertexArray = 0, vertexBuffer = 0, indexBuffer = 0;
#endif
};

} // namespace libretrodroid

#endif // LIBRETRODROID_GLGRAPHICS_H
