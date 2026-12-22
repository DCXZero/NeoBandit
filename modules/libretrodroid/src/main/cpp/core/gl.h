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

#ifndef LIBRETRODROID_GL_H
#define LIBRETRODROID_GL_H

// Lemuroid-S: the one place core/ gets its OpenGL declarations from: OpenGL ES 3 (Android, and the
// headless runner through Mesa) or desktop OpenGL; other graphics APIs plug in here later.
#ifdef LEMUROID_DESKTOP_GL
#include "desktopgl.h"
#else
#include <GLES3/gl3.h>
#include <GLES3/gl3ext.h>
#endif

namespace libretrodroid::glsl {

// The shaders are written in OpenGL ES 2's language (no version line). Desktop OpenGL understands
// their precision words from version 1.30 on, where "texture" is also a function: the picture's
// uniform gets another name, so no driver mixes them up.
// A "core" context doesn't have the old words: they are translated.
#ifdef LEMUROID_DESKTOP_GL
inline const char* header(GLenum shaderType) {
    constexpr GLenum CONTEXT_PROFILE_MASK = 0x9126, CORE_PROFILE = 1;
    GLint profile = 0;
    // Before OpenGL 3.2 there are no profiles: an error, and 0.
    glGetIntegerv(CONTEXT_PROFILE_MASK, &profile);
    glGetError();
    if ((profile & CORE_PROFILE) == 0) return "#version 130\n#define texture sourceTexture\n";
    return shaderType == GL_VERTEX_SHADER
        ? "#version 150\n#define attribute in\n#define varying out\n"
          "#define texture2D(image, place) textureOffset(image, place, ivec2(0))\n#define texture sourceTexture\n"
        : "#version 150\n#define varying in\nout vec4 resultColor;\n#define gl_FragColor resultColor\n"
          "#define texture2D(image, place) textureOffset(image, place, ivec2(0))\n#define texture sourceTexture\n";
}
inline constexpr const char* TEXTURE = "sourceTexture";
#else
inline const char* header(GLenum) { return ""; }
inline constexpr const char* TEXTURE = "texture";
#endif

} // namespace libretrodroid::glsl

#endif //LIBRETRODROID_GL_H
