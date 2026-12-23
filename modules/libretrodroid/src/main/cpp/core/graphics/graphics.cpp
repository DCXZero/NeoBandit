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

#include "graphics.h"

#include <stdexcept>

namespace libretrodroid {

ShaderSource overShaderSource() {
    return {"over", R"(
attribute vec4 vPosition;
attribute vec2 vCoordinate;
varying mediump vec2 coords;
void main() {
    coords = vCoordinate;
    gl_Position = vPosition;
}
)", R"(
precision mediump float;
varying mediump vec2 coords;
uniform lowp sampler2D texture;
uniform mediump float opacity;
void main() {
    gl_FragColor = texture2D(texture, coords) * opacity;
}
)"};
}

void Graphics::drawOver(const Picture& picture, const Area& area, float opacity) {
    if (!overShader) overShader = createShader(overShaderSource());
    if (!overShader) throw std::runtime_error("Cannot create the shader of the texts");
    // The first row at the top.
    static constexpr float VERTICES[12] = {-1, 1, -1, -1, 1, 1, 1, 1, -1, -1, 1, -1};
    static constexpr float COORDINATES[12] = {0, 0, 0, 1, 1, 0, 1, 0, 0, 1, 1, 1};
    Draw over;
    over.shader = overShader.get();
    over.vertices = VERTICES;
    over.coordinates = COORDINATES;
    over.picture = &picture;
    over.values.opacity = opacity;
    over.area = area;
    over.blend = true;
    draw(over);
}

} // namespace libretrodroid
