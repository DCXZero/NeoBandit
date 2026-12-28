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

#ifndef LIBRETRODROID_COMPILEDSHADER_H
#define LIBRETRODROID_COMPILEDSHADER_H

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace libretrodroid {

/** A shader compiled ahead, for the APIs that don't take its sources (see vulkan/ and direct3d/makeshaders.py). */
struct CompiledShader {
    const char* name;
    const uint32_t* vertex;
    size_t vertexSize;
    const uint32_t* fragment;
    size_t fragmentSize;
    /** "NAME:float|NAME:int", in the order of their numbers. */
    const char* constants;

    /** The bits of each constant, in that order, from ShaderSource::constants. */
    std::vector<uint32_t> bitsOf(const std::unordered_map<std::string, std::string>& values) const {
        std::vector<uint32_t> result;
        std::string names = constants;
        while (!names.empty()) {
            const auto colon = names.find(':'), end = std::min(names.find('|'), names.size());
            const auto value = values.find(names.substr(0, colon));
            if (value == values.end()) throw std::runtime_error("The shader " + std::string(name) + " needs " + names.substr(0, colon));
            uint32_t bits = 0;
            if (names.compare(colon + 1, end - colon - 1, "float") == 0) {
                const float real = std::strtof(value->second.c_str(), nullptr);
                std::memcpy(&bits, &real, sizeof(bits));
            } else {
                bits = uint32_t(std::strtol(value->second.c_str(), nullptr, 10));
            }
            result.push_back(bits);
            names.erase(0, end + 1);
        }
        return result;
    }
};

} // namespace libretrodroid

#endif // LIBRETRODROID_COMPILEDSHADER_H
