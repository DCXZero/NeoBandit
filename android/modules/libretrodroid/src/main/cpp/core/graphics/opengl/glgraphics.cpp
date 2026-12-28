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

#include "glgraphics.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>
#include <stdexcept>
#include <vector>

#include "log.h"

namespace libretrodroid {

static void logString(const char* name, GLenum which) {
    LOGI("GL %s = %s\n", name, reinterpret_cast<const char*>(glGetString(which)));
}

// Pictures

class GlGraphics::GlPicture : public Picture {
public:
    GlPicture(const GlGraphics& owner, unsigned width, unsigned height, bool linear) : Picture(width, height), owner(owner) {
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        filter(linear);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    ~GlPicture() override {
        if (owner.lost) return;
        if (framebuffer != 0) glDeleteFramebuffers(1, &framebuffer);
        glDeleteTextures(1, &texture);
    }

    void setFormat(PixelFormat pixels) {
        glBindTexture(GL_TEXTURE_2D, texture);
        // OpenGL ES 2 can't swap red and blue when it reads them.
        swapped = pixels == PixelFormat::XRGB8888 && owner.version < 3;
        if (pixels == PixelFormat::XRGB8888 && !swapped) {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_R, GL_BLUE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_B, GL_RED);
        }
        if (pixels == PixelFormat::RGB565) {
            bytesPerPixel = 2;
            format = GL_RGB;
            type = GL_UNSIGNED_SHORT_5_6_5;
        }
        const GLint internal = bytesPerPixel == 4 ? GL_RGBA : owner.version < 3 ? GL_RGB : GL_RGB565;
        glTexImage2D(GL_TEXTURE_2D, 0, internal, GLsizei(width), GLsizei(height), 0, format, type, nullptr);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    void upload(const void* rows, size_t pitch) override {
        glBindTexture(GL_TEXTURE_2D, texture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, bytesPerPixel);
        if (swapped) rows = swapRedAndBlue(rows, pitch);
        if (owner.version >= 3) {
            glPixelStorei(GL_UNPACK_ROW_LENGTH, GLint(pitch / size_t(bytesPerPixel)));
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, GLsizei(width), GLsizei(height), format, type, rows);
            glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        } else if (pitch == size_t(bytesPerPixel) * width) {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, GLsizei(width), GLsizei(height), format, type, rows);
        } else {
            for (unsigned row = 0; row < height; row++) {
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, GLint(row), GLsizei(width), 1, format, type, static_cast<const char*>(rows) + pitch * row);
            }
        }
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    void setLinear(bool linear) override {
        glBindTexture(GL_TEXTURE_2D, texture);
        filter(linear);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    GLuint texture = 0, framebuffer = 0;

private:
    static void filter(bool linear) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, linear ? GL_LINEAR : GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, linear ? GL_LINEAR : GL_NEAREST);
    }

    /** Into our own memory: the picture is the core's, which may draw only part of the next one over it. */
    const void* swapRedAndBlue(const void* rows, size_t pitch) {
        converted.resize(frameBytes(width, height, pitch, 4));
        const auto* pixels = static_cast<const uint8_t*>(rows);
        for (size_t i = 0; i + 3 < converted.size(); i += 4) {
            converted[i] = pixels[i + 2];
            converted[i + 1] = pixels[i + 1];
            converted[i + 2] = pixels[i];
            converted[i + 3] = pixels[i + 3];
        }
        return converted.data();
    }

    const GlGraphics& owner;
    int bytesPerPixel = 4;
    GLenum format = GL_RGBA, type = GL_UNSIGNED_BYTE;
    bool swapped = false;
    std::vector<uint8_t> converted;
};

std::unique_ptr<Picture> GlGraphics::createPicture(unsigned width, unsigned height, PixelFormat format, bool linear) {
    auto picture = std::make_unique<GlPicture>(*this, width, height, linear);
    picture->setFormat(format);
    return picture;
}

std::unique_ptr<Picture> GlGraphics::createTarget(unsigned width, unsigned height, bool linear, bool mirrored) {
    auto picture = std::make_unique<GlPicture>(*this, width, height, linear);
    glBindTexture(GL_TEXTURE_2D, picture->texture);
    if (version >= 3) glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, GLsizei(width), GLsizei(height));
    else glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, GLsizei(width), GLsizei(height), 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    if (mirrored) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_MIRRORED_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_MIRRORED_REPEAT);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    glGenFramebuffers(1, &picture->framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, picture->framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, picture->texture, 0);
    const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!complete) throw std::runtime_error("Cannot create framebuffer");
    return picture;
}

// Shaders

class GlGraphics::GlShader : public Shader {
public:
    GlShader(const GlGraphics& owner, GLuint program) : program(program), owner(owner) {
        const auto place = [program](const char* name) { return glGetUniformLocation(program, name); };
        picture = place(glsl::TEXTURE);
        previous = place("previousPass");
        foregroundBounds = place("foregroundBounds");
        textureSize = place("textureSize");
        consoleSize = place("consoleSize");
        direction = place("direction");
        shownSize = place("shownSize");
        screenDensity = place("screenDensity");
        blendFactor = place("blendFactor");
        opacity = place("opacity");
    }
    ~GlShader() override {
        if (!owner.lost) glDeleteProgram(program);
    }

    /** Those that a shader doesn't have are at -1, which OpenGL ignores. */
    void set(const ShaderValues& values) const {
        glUniform1i(picture, 0);
        glUniform1i(previous, 1);
        glUniform4f(foregroundBounds, values.foregroundBounds[0], values.foregroundBounds[1], values.foregroundBounds[2], values.foregroundBounds[3]);
        glUniform2f(textureSize, values.textureSize[0], values.textureSize[1]);
        glUniform2f(consoleSize, values.consoleSize[0], values.consoleSize[1]);
        glUniform2f(direction, values.direction[0], values.direction[1]);
        glUniform2f(shownSize, values.shownSize[0], values.shownSize[1]);
        glUniform1f(screenDensity, values.screenDensity);
        glUniform1f(blendFactor, values.blendFactor);
        glUniform1f(opacity, values.opacity);
    }

    const GLuint program;
    GLint previous = -1;

private:
    const GlGraphics& owner;
    GLint picture = -1, foregroundBounds = -1, textureSize = -1, consoleSize = -1, direction = -1, shownSize = -1;
    GLint screenDensity = -1, blendFactor = -1, opacity = -1;
};

static constexpr GLuint POSITION = 0, COORDINATE = 1, COLOR = 2;

static GLuint loadShader(GLenum type, const std::string& source) {
    const GLuint shader = glCreateShader(type);
    if (shader == 0) return 0;

    const char* sources[] = { glsl::header(type), source.c_str() };
    glShaderSource(shader, 2, sources, nullptr);
    glCompileShader(shader);
    GLint compiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled) return shader;

    GLint length = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
    std::vector<char> info(size_t(std::max(length, 0)) + 1, 0);
    glGetShaderInfoLog(shader, static_cast<GLsizei>(info.size()), nullptr, info.data());
    LOGE("Could not compile shader %d:\n%s\n", type, info.data());
    glDeleteShader(shader);
    return 0;
}

std::unique_ptr<Shader> GlGraphics::createShader(const ShaderSource& source) {
    const GLuint vertex = loadShader(GL_VERTEX_SHADER, source.vertex);
    const GLuint fragment = vertex != 0 ? loadShader(GL_FRAGMENT_SHADER, source.fragment) : 0;
    GLuint program = fragment != 0 ? glCreateProgram() : 0;
    if (program != 0) {
        glAttachShader(program, vertex);
        glAttachShader(program, fragment);
        glBindAttribLocation(program, POSITION, "vPosition");
        glBindAttribLocation(program, COORDINATE, "vCoordinate");
        if (source.mesh) glBindAttribLocation(program, COLOR, "vColor");
        glLinkProgram(program);
        GLint linked = GL_FALSE;
        glGetProgramiv(program, GL_LINK_STATUS, &linked);
        if (linked != GL_TRUE) {
            GLint length = 0;
            glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
            std::vector<char> info(size_t(std::max(length, 0)) + 1, 0);
            glGetProgramInfoLog(program, static_cast<GLsizei>(info.size()), nullptr, info.data());
            LOGE("Could not link program:\n%s\n", info.data());
            glDeleteProgram(program);
            program = 0;
        }
    }
    // The program keeps what it needs: the shaders go with it (0 is ignored).
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    if (program == 0) return nullptr;
    return std::make_unique<GlShader>(*this, program);
}

// Drawing

GlGraphics::GlGraphics(int version) : version(version) {
    logString("Version", GL_VERSION);
    logString("Vendor", GL_VENDOR);
    logString("Renderer", GL_RENDERER);
    logString("Extensions", GL_EXTENSIONS);
    initializeGLESLogCallbackIfNeeded();
    GLint most = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &most);
    if (most > 0) largest = unsigned(most);
    glUseProgram(0);
}

GlGraphics::~GlGraphics() {
    freeShaders();
    // Some drivers crash when the context goes while they still draw (Mesa's llvmpipe).
    if (!lost) glFinish();
}

void GlGraphics::setScreenSize(unsigned width, unsigned height) {
    screenWidth = width;
    screenHeight = height;
}

void GlGraphics::clearScreen() {
    glDisable(GL_DEPTH_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

/** Points the shader's two inputs at the corners. Without buffers they're read when it draws. */
void GlGraphics::setCorners(const Draw& draw) {
#ifdef LEMUROID_DESKTOP_GL
    if (vertexArray == 0) {
        glGenVertexArrays(1, &vertexArray);
        glGenBuffers(1, &vertexBuffer);
    }
    glBindVertexArray(vertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
    std::array<float, 24> both {};
    std::copy_n(draw.vertices, 12, both.begin());
    std::copy_n(draw.coordinates, 12, both.begin() + 12);
    glBufferData(GL_ARRAY_BUFFER, sizeof(both), both.data(), GL_STREAM_DRAW);
    glVertexAttribPointer(POSITION, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glVertexAttribPointer(COORDINATE, 2, GL_FLOAT, GL_FALSE, 0, reinterpret_cast<const void*>(12 * sizeof(float)));
#else
    glVertexAttribPointer(POSITION, 2, GL_FLOAT, GL_FALSE, 0, draw.vertices);
    glVertexAttribPointer(COORDINATE, 2, GL_FLOAT, GL_FALSE, 0, draw.coordinates);
#endif
    glEnableVertexAttribArray(POSITION);
    glEnableVertexAttribArray(COORDINATE);
}

void GlGraphics::draw(const Draw& draw) {
    const auto& shader = static_cast<const GlShader&>(*draw.shader);
    const auto* target = static_cast<const GlPicture*>(draw.target);
    glBindFramebuffer(GL_FRAMEBUFFER, target != nullptr ? target->framebuffer : 0);
    if (target != nullptr) glViewport(0, 0, GLsizei(target->width), GLsizei(target->height));
    else glViewport(draw.area.x, draw.area.y, GLsizei(draw.area.width), GLsizei(draw.area.height));
    glUseProgram(shader.program);

#ifdef LEMUROID_DESKTOP_GL
    GLint oldArray = 0, oldBuffer = 0;
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &oldArray);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &oldBuffer);
#endif
    setCorners(draw);

    const bool twoPictures = draw.previous != nullptr && shader.previous != -1;
    if (twoPictures) {
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, static_cast<const GlPicture*>(draw.previous)->texture);
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, static_cast<const GlPicture*>(draw.picture)->texture);
    shader.set(draw.values);

    if (draw.blend) {
        glEnable(GL_BLEND);
        glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
        // The window itself stays opaque.
        glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    }
    glDrawArrays(GL_TRIANGLES, 0, 6);
    if (draw.blend) glDisable(GL_BLEND);

    glDisableVertexAttribArray(POSITION);
    glDisableVertexAttribArray(COORDINATE);
#ifdef LEMUROID_DESKTOP_GL
    glBindVertexArray(GLuint(oldArray));
    glBindBuffer(GL_ARRAY_BUFFER, GLuint(oldBuffer));
#endif
    if (twoPictures) {
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
}

void GlGraphics::drawParts(const Shader& shader, const ShaderValues& values, const Mesh& mesh, const MeshPart* parts, size_t count) {
    const auto& program = static_cast<const GlShader&>(shader);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, GLsizei(screenWidth), GLsizei(screenHeight));
    glUseProgram(program.program);
    program.set(values);

    const auto* corners = reinterpret_cast<const uint8_t*>(mesh.corners);
    const uint16_t* indices = mesh.indices;
#ifdef LEMUROID_DESKTOP_GL
    GLint oldArray = 0, oldBuffer = 0;
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &oldArray);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &oldBuffer);
    if (vertexArray == 0) {
        glGenVertexArrays(1, &vertexArray);
        glGenBuffers(1, &vertexBuffer);
    }
    glBindVertexArray(vertexArray);
    if (indexBuffer == 0) glGenBuffers(1, &indexBuffer);
    glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(mesh.cornerCount * sizeof(Corner)), mesh.corners, GL_STREAM_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, indexBuffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(mesh.indexCount * sizeof(uint16_t)), mesh.indices, GL_STREAM_DRAW);
    corners = nullptr;
    indices = nullptr;
#endif
    glVertexAttribPointer(POSITION, 2, GL_FLOAT, GL_FALSE, sizeof(Corner), corners + offsetof(Corner, x));
    glVertexAttribPointer(COORDINATE, 2, GL_FLOAT, GL_FALSE, sizeof(Corner), corners + offsetof(Corner, u));
    glVertexAttribPointer(COLOR, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Corner), corners + offsetof(Corner, color));
    for (const GLuint each : {POSITION, COORDINATE, COLOR}) glEnableVertexAttribArray(each);

    glEnable(GL_BLEND);
    glEnable(GL_SCISSOR_TEST);
    glBlendEquationSeparate(GL_FUNC_ADD, GL_FUNC_ADD);
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glActiveTexture(GL_TEXTURE0);
    for (size_t i = 0; i < count; i++) {
        const auto& part = parts[i];
        glScissor(part.inside.x, part.inside.y, GLsizei(part.inside.width), GLsizei(part.inside.height));
        glBindTexture(GL_TEXTURE_2D, static_cast<const GlPicture*>(part.picture)->texture);
        glDrawElements(GL_TRIANGLES, GLsizei(part.indexCount), GL_UNSIGNED_SHORT, indices + part.firstIndex);
    }
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);

    for (const GLuint each : {POSITION, COORDINATE, COLOR}) glDisableVertexAttribArray(each);
#ifdef LEMUROID_DESKTOP_GL
    glBindVertexArray(GLuint(oldArray));
    glBindBuffer(GL_ARRAY_BUFFER, GLuint(oldBuffer));
#endif
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
}

void GlGraphics::readScreen(const Area& area, uint8_t* pixels) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (version >= 3) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        glPixelStorei(GL_PACK_ROW_LENGTH, 0);
    }
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(area.x, area.y, GLsizei(area.width), GLsizei(area.height), GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    // OpenGL's first row is the bottom one.
    const size_t row = size_t(area.width) * 4;
    std::vector<uint8_t> kept(row);
    for (unsigned top = 0, bottom = area.height; top + 1 < bottom--; top++) {
        std::memcpy(kept.data(), pixels + top * row, row);
        std::memcpy(pixels + top * row, pixels + bottom * row, row);
        std::memcpy(pixels + bottom * row, kept.data(), row);
    }
}

// Cores that draw with OpenGL

void GlGraphics::setCoreScreen(unsigned width, unsigned height, bool depth, bool stencil) {
    if (coreBuffer == 0) {
        useDepth = depth;
        useStencil = stencil;
        coreWidth = std::max(width, 1u);
        coreHeight = std::max(height, 1u);
        // Its id stays the same for good, also after a lost graphics context (it's the first one made).
        // Some cores (mupen64plus) ask for it once, when they start: with a new id they kept drawing into
        // the old one and the screen stayed black.
        glGenFramebuffers(1, &coreBuffer);
        makeCoreScreen();
        return;
    }
    // A picture without a size can't have a framebuffer: the last one stays.
    if (width == 0 || height == 0 || (coreWidth == width && coreHeight == height)) return;
    coreWidth = width;
    coreHeight = height;
    coreChanged = true;
}

void GlGraphics::makeCoreScreen() {
    auto picture = std::make_unique<GlPicture>(*this, coreWidth, coreHeight, true);
    glBindTexture(GL_TEXTURE_2D, picture->texture);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, GLsizei(coreWidth), GLsizei(coreHeight));
    glBindTexture(GL_TEXTURE_2D, 0);

    const GLuint oldDepth = coreDepth;
    coreDepth = 0;
    glBindFramebuffer(GL_FRAMEBUFFER, coreBuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, picture->texture, 0);
    if (useDepth) {
        glGenRenderbuffers(1, &coreDepth);
        glBindRenderbuffer(GL_RENDERBUFFER, coreDepth);
        glRenderbufferStorage(GL_RENDERBUFFER, useStencil ? GL_DEPTH24_STENCIL8 : GL_DEPTH_COMPONENT16, GLsizei(coreWidth), GLsizei(coreHeight));
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, useStencil ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, coreDepth);
    }
    const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    if (oldDepth != 0) glDeleteRenderbuffers(1, &oldDepth);
    core = std::move(picture);
    if (!complete) {
        LOGE("Error while creating framebuffer. Leaving!");
        throw std::runtime_error("Cannot create framebuffer");
    }
}

Picture* GlGraphics::corePicture(unsigned width, unsigned height) {
    // Some cores draw a bigger picture than the size they announce (vecx: the announced one is its
    // software picture's): without this it's cut off, from the next frame on it isn't.
    if (width > coreWidth || height > coreHeight) setCoreScreen(width, height, useDepth, useStencil);
    if (coreChanged) {
        makeCoreScreen();
        coreChanged = false;
    }
    return core.get();
}

uintptr_t GlGraphics::coreFramebuffer() { return coreBuffer; }

/** What the core left bound, and what drawing relies on. */
struct GlGraphics::CoreState {
    static constexpr int UNITS = 2;
    static constexpr GLenum SWITCHES[] = {
        GL_BLEND, GL_SCISSOR_TEST, GL_STENCIL_TEST, GL_DEPTH_TEST, GL_CULL_FACE, GL_DITHER,
        GL_RASTERIZER_DISCARD, GL_SAMPLE_ALPHA_TO_COVERAGE, GL_POLYGON_OFFSET_FILL,
#ifdef LEMUROID_DESKTOP_GL
        // Not in the ES header: logic operations, sRGB, and the old alpha test (an error in newer contexts).
        0x0BF2, 0x8DB9, 0x0BC0,
#endif
    };
#ifndef LEMUROID_DESKTOP_GL
    // Those of vertex array 0 that drawing points at its own memory and turns off: a core drawing with
    // vertex array 0 relies on them staying as it left them.
    static constexpr GLuint ATTRIBUTES = 3;
    struct Attribute {
        GLint enabled = 0, size = 4, type = GL_FLOAT, normalized = 0, stride = 0, integer = 0, buffer = 0;
        void* pointer = nullptr;
    } attributes[ATTRIBUTES];
#endif
    GLfloat clearColor[4] = {};
    GLint vertexArray = 0, arrayBuffer = 0, program = 0, unpackBuffer = 0, packBuffer = 0;
    GLint unpackAlignment = 4, unpackRowLength = 0, packAlignment = 4, packRowLength = 0;
    GLint drawFramebuffer = 0, readFramebuffer = 0, activeTexture = GL_TEXTURE0;
    GLint blend[6] = {};
    GLint textures[UNITS] = {}, samplers[UNITS] = {};
    GLint viewport[4] = {}, scissor[4] = {};
    GLboolean colorMask[4] = {};
    GLboolean enabled[std::size(SWITCHES)] = {};
};

void GlGraphics::saveCoreState() {
    coreState = std::make_unique<CoreState>();
    auto& state = *coreState;
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &state.vertexArray);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &state.arrayBuffer);
    glGetIntegerv(GL_CURRENT_PROGRAM, &state.program);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &state.drawFramebuffer);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &state.readFramebuffer);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &state.unpackBuffer);
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &state.packBuffer);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &state.unpackAlignment);
    glGetIntegerv(GL_UNPACK_ROW_LENGTH, &state.unpackRowLength);
    glGetIntegerv(GL_PACK_ALIGNMENT, &state.packAlignment);
    glGetIntegerv(GL_PACK_ROW_LENGTH, &state.packRowLength);
    glGetIntegerv(GL_BLEND_SRC_RGB, &state.blend[0]);
    glGetIntegerv(GL_BLEND_DST_RGB, &state.blend[1]);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &state.blend[2]);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &state.blend[3]);
    glGetIntegerv(GL_BLEND_EQUATION_RGB, &state.blend[4]);
    glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &state.blend[5]);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &state.activeTexture);
    for (GLuint unit = 0; unit < CoreState::UNITS; unit++) {
        glActiveTexture(GL_TEXTURE0 + unit);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &state.textures[unit]);
        glGetIntegerv(GL_SAMPLER_BINDING, &state.samplers[unit]);
        glBindSampler(unit, 0);
    }
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_VIEWPORT, state.viewport);
    glGetIntegerv(GL_SCISSOR_BOX, state.scissor);
    glGetBooleanv(GL_COLOR_WRITEMASK, state.colorMask);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, state.clearColor);
    for (size_t i = 0; i < std::size(CoreState::SWITCHES); i++) {
        state.enabled[i] = glIsEnabled(CoreState::SWITCHES[i]);
        if (state.enabled[i]) glDisable(CoreState::SWITCHES[i]);
    }
    // Of the names this kind of context doesn't have.
    while (glGetError() != GL_NO_ERROR) {}

#ifndef LEMUROID_DESKTOP_GL
    glBindVertexArray(0);
    for (GLuint i = 0; i < CoreState::ATTRIBUTES; i++) {
        auto& each = state.attributes[i];
        glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &each.enabled);
        glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_SIZE, &each.size);
        glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_TYPE, &each.type);
        glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_NORMALIZED, &each.normalized);
        glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &each.stride);
        glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_INTEGER, &each.integer);
        glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &each.buffer);
        glGetVertexAttribPointerv(i, GL_VERTEX_ATTRIB_ARRAY_POINTER, &each.pointer);
    }
#endif
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
}

void GlGraphics::restoreCoreState() {
    if (!coreState) return;
    const auto& state = *coreState;
#ifndef LEMUROID_DESKTOP_GL
    glBindVertexArray(0);
    for (GLuint i = 0; i < CoreState::ATTRIBUTES; i++) {
        const auto& each = state.attributes[i];
        glBindBuffer(GL_ARRAY_BUFFER, GLuint(each.buffer));
        if (each.integer) glVertexAttribIPointer(i, each.size, GLenum(each.type), each.stride, each.pointer);
        else glVertexAttribPointer(i, each.size, GLenum(each.type), each.normalized ? GL_TRUE : GL_FALSE, each.stride, each.pointer);
        if (each.enabled) glEnableVertexAttribArray(i); else glDisableVertexAttribArray(i);
    }
#endif
    glClearColor(state.clearColor[0], state.clearColor[1], state.clearColor[2], state.clearColor[3]);
    for (size_t i = 0; i < std::size(CoreState::SWITCHES); i++) if (state.enabled[i]) glEnable(CoreState::SWITCHES[i]);
    glBlendFuncSeparate(GLenum(state.blend[0]), GLenum(state.blend[1]), GLenum(state.blend[2]), GLenum(state.blend[3]));
    glBlendEquationSeparate(GLenum(state.blend[4]), GLenum(state.blend[5]));
    glColorMask(state.colorMask[0], state.colorMask[1], state.colorMask[2], state.colorMask[3]);
    glViewport(state.viewport[0], state.viewport[1], state.viewport[2], state.viewport[3]);
    glScissor(state.scissor[0], state.scissor[1], state.scissor[2], state.scissor[3]);
    for (GLuint unit = 0; unit < CoreState::UNITS; unit++) {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, GLuint(state.textures[unit]));
        glBindSampler(unit, GLuint(state.samplers[unit]));
    }
    glActiveTexture(GLenum(state.activeTexture));
    glPixelStorei(GL_UNPACK_ALIGNMENT, state.unpackAlignment);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, state.unpackRowLength);
    glPixelStorei(GL_PACK_ALIGNMENT, state.packAlignment);
    glPixelStorei(GL_PACK_ROW_LENGTH, state.packRowLength);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, GLuint(state.unpackBuffer));
    glBindBuffer(GL_PIXEL_PACK_BUFFER, GLuint(state.packBuffer));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, GLuint(state.drawFramebuffer));
    glBindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(state.readFramebuffer));
    glUseProgram(GLuint(state.program));
    glBindVertexArray(GLuint(state.vertexArray));
    glBindBuffer(GL_ARRAY_BUFFER, GLuint(state.arrayBuffer));
    coreState.reset();
}

} // namespace libretrodroid
