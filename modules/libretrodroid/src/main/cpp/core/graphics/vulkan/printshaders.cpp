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

// NeoBandit: writes every shader's sources, for makeshaders.py.

#include <cstdio>
#include <map>

#include "graphics/graphics.h"
#include "immersivemode.h"
#include "shadermanager.h"

using libretrodroid::ShaderManager;

static void print(const libretrodroid::ShaderSource& shader) {
    std::printf("@shader %s\n", shader.name.c_str());
    for (const auto& [name, value] : std::map<std::string, std::string>(shader.constants.begin(), shader.constants.end())) {
        std::printf("@constant %s %s\n", name.c_str(), value.c_str());
    }
    std::printf("@vertex\n%s\n@fragment\n%s\n", shader.vertex.c_str(), shader.fragment.c_str());
}

int main() {
    for (int type = 0; type <= int(ShaderManager::Type::SHADER_SCALE2X); type++) {
        for (const auto& pass : ShaderManager::getShader({ ShaderManager::Type(type), {} }).passes) print(pass.source);
    }
    const libretrodroid::ImmersiveMode immersive;
    print(immersive.blendShaderSource());
    print(immersive.blurShaderSource());
    print(immersive.backgroundShaderSource());
    print(libretrodroid::overShaderSource());
    print(libretrodroid::meshShaderSource());
}
