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

#include "gl.h"

#include <stdexcept>
#include <string>

#include "platform.h"

#define LEMUROID_GL_DEFINE(type, name) type lemuroid_##name = nullptr;
LEMUROID_GL_FUNCTIONS(LEMUROID_GL_DEFINE)

namespace libretrodroid::desktopgl {

template <typename T>
static void find(T& function, const char* name) {
    function = reinterpret_cast<T>(platform::glProcAddress(name));
    if (function == nullptr) throw std::runtime_error(std::string("The graphics driver lacks ") + name);
}

void load() {
#define LEMUROID_GL_LOAD(type, name) find(lemuroid_##name, #name);
    LEMUROID_GL_FUNCTIONS(LEMUROID_GL_LOAD)
}

} // namespace libretrodroid::desktopgl
