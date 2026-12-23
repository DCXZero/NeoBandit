// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#ifndef LIBRETRODROID_CORNERS_H
#define LIBRETRODROID_CORNERS_H

#include <algorithm>
#include <array>

#include "gl.h"

namespace libretrodroid {

/** Desktop OpenGL only: what Corners keeps between frames. It goes with the context. */
struct CornerBuffers {
    GLuint vertexArray = 0, vertexBuffer = 0;
};

/** Points a shader's two inputs at a rectangle's corners: where they go and what part of the picture they show. */
class Corners {
public:
#ifdef LEMUROID_DESKTOP_GL
    // In a vertex array of our own: "core" contexts don't draw from the app's memory, and what the core
    // left in its own stays as it was.
    explicit Corners(CornerBuffers& buffers) {
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vertexArray);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &arrayBuffer);
        if (buffers.vertexArray == 0) {
            glGenVertexArrays(1, &buffers.vertexArray);
            glGenBuffers(1, &buffers.vertexBuffer);
        }
        glBindVertexArray(buffers.vertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, buffers.vertexBuffer);
    }
    ~Corners() {
        glBindVertexArray(GLuint(vertexArray));
        glBindBuffer(GL_ARRAY_BUFFER, GLuint(arrayBuffer));
    }
#else
    explicit Corners(CornerBuffers&) {}
#endif
    Corners(const Corners&) = delete;
    Corners& operator=(const Corners&) = delete;

    /** Without buffers they're read when it draws: both must still be there. */
    void set(GLint positionHandle, GLint coordinateHandle, const float* vertices, const float* coordinates) {
#ifdef LEMUROID_DESKTOP_GL
        std::array<float, 24> both {};
        std::copy_n(vertices, 12, both.begin());
        std::copy_n(coordinates, 12, both.begin() + 12);
        glBufferData(GL_ARRAY_BUFFER, sizeof(both), both.data(), GL_STREAM_DRAW);
        glVertexAttribPointer(positionHandle, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glVertexAttribPointer(coordinateHandle, 2, GL_FLOAT, GL_FALSE, 0, reinterpret_cast<const void*>(12 * sizeof(float)));
#else
        glVertexAttribPointer(positionHandle, 2, GL_FLOAT, GL_FALSE, 0, vertices);
        glVertexAttribPointer(coordinateHandle, 2, GL_FLOAT, GL_FALSE, 0, coordinates);
#endif
        glEnableVertexAttribArray(positionHandle);
        glEnableVertexAttribArray(coordinateHandle);
    }

#ifdef LEMUROID_DESKTOP_GL
private:
    GLint vertexArray = 0, arrayBuffer = 0;
#endif
};

} // namespace libretrodroid

#endif // LIBRETRODROID_CORNERS_H
