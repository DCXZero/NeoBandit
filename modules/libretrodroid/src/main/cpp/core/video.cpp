/*
 *     Copyright (C) 2019  Filippo Scognamiglio
 *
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

#include <algorithm>
#include "gl.h"
#include <cstdlib>
#include <string>
#include <cmath>
#include <utility>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "log.h"

#include "video.h"
#include "renderers/es3/framebufferrenderer.h"
#include "renderers/es3/imagerendereres3.h"
#include "renderers/es2/imagerendereres2.h"

namespace libretrodroid {

static void printGLString(const char *name, GLenum s) {
    const char *v = (const char *) glGetString(s);
    LOGI("GL %s = %s\n", name, v);
}

GLuint loadShader(GLenum shaderType, const char* pSource) {
    GLuint shader = glCreateShader(shaderType);
    if (!shader) return 0;

    const char* sources[] = { glsl::header(shaderType), pSource };
    glShaderSource(shader, 2, sources, nullptr);
    glCompileShader(shader);
    GLint compiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled) return shader;

    GLint infoLen = 0;
    glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &infoLen);
    std::vector<char> info(std::max(infoLen, 0) + 1, 0);
    glGetShaderInfoLog(shader, static_cast<GLsizei>(info.size()), nullptr, info.data());
    LOGE("Could not compile shader %d:\n%s\n", shaderType, info.data());
    glDeleteShader(shader);
    return 0;
}

GLuint createProgram(const char* pVertexSource, const char* pFragmentSource) {
    GLuint vertexShader = loadShader(GL_VERTEX_SHADER, pVertexSource);
    GLuint pixelShader = vertexShader ? loadShader(GL_FRAGMENT_SHADER, pFragmentSource) : 0;
    GLuint program = pixelShader ? glCreateProgram() : 0;
    if (program) {
        glAttachShader(program, vertexShader);
        glAttachShader(program, pixelShader);
        glLinkProgram(program);
        GLint linkStatus = GL_FALSE;
        glGetProgramiv(program, GL_LINK_STATUS, &linkStatus);
        if (linkStatus != GL_TRUE) {
            GLint infoLen = 0;
            glGetProgramiv(program, GL_INFO_LOG_LENGTH, &infoLen);
            std::vector<char> info(std::max(infoLen, 0) + 1, 0);
            glGetProgramInfoLog(program, static_cast<GLsizei>(info.size()), nullptr, info.data());
            LOGE("Could not link program:\n%s\n", info.data());
            glDeleteProgram(program);
            program = 0;
        }
    }
    // The program keeps what it needs: the shaders go with it (0 is ignored).
    glDeleteShader(vertexShader);
    glDeleteShader(pixelShader);
    return program;
}

static void deletePrograms(const std::vector<Video::ShaderChainEntry>& chain) {
    for (const auto& entry : chain) {
        if (entry.gProgram) glDeleteProgram(entry.gProgram);
    }
}

/** The programs of a filter, one per pass; empty when the device can't build one of them. */
static std::vector<Video::ShaderChainEntry> buildPrograms(const ShaderManager::Chain& shaders) {
    std::vector<Video::ShaderChainEntry> result;
    for (const auto& item : shaders.passes) {
        Video::ShaderChainEntry shader { };
        shader.gProgram = createProgram(item.vertex.data(), item.fragment.data());
        if (!shader.gProgram) {
            deletePrograms(result);
            return {};
        }

        shader.gvPositionHandle = glGetAttribLocation(shader.gProgram, "vPosition");
        shader.gvCoordinateHandle = glGetAttribLocation(shader.gProgram, "vCoordinate");
        shader.gTextureHandle = glGetUniformLocation(shader.gProgram, glsl::TEXTURE);
        shader.gPreviousPassTextureHandle = glGetUniformLocation(shader.gProgram, "previousPass");
        shader.gTextureSizeHandle = glGetUniformLocation(shader.gProgram, "textureSize");
        shader.gConsoleSizeHandle = glGetUniformLocation(shader.gProgram, "consoleSize");
        shader.gScreenDensityHandle = glGetUniformLocation(shader.gProgram, "screenDensity");
        result.push_back(shader);
    }
    return result;
}

void Video::updateProgram() {
    if (loadedShaderType.has_value() && loadedShaderType.value() == requestedShaderConfig) {
        return;
    }

    auto shaders = ShaderManager::getShader(requestedShaderConfig);
    auto programs = buildPrograms(shaders);
    if (programs.empty()) {
        // Lemuroid-S: a filter this device's driver refuses shows the plain picture, not an error.
        LOGE("Could not build the video filter, using the default one.");
        shaders = ShaderManager::getShader(ShaderManager::Config { ShaderManager::Type::SHADER_DEFAULT, { } });
        programs = buildPrograms(shaders);
        if (programs.empty()) throw std::runtime_error("Cannot create gl program");
    }

    // The old programs aren't used any more: free them instead of leaking one set per filter change.
    deletePrograms(shadersChain);
    shadersChain = std::move(programs);
    loadedShaderType = requestedShaderConfig;
    consoleSizes.clear();
    if (const auto sizes = requestedShaderConfig.params.find("CONSOLE_SIZES"); sizes != requestedShaderConfig.params.end()) {
        std::istringstream text(sizes->second);
        float width, height;
        char separator;
        while (text >> width >> separator >> height) {
            if (width > 0 && height > 0) consoleSizes.emplace_back(width, height);
            text >> separator;
        }
    }

    renderer->setShaders(shaders);
}

/** Points the filter's two inputs at the picture's corners. */
#ifdef LEMUROID_DESKTOP_GL
class Video::Corners {
public:
    // In a vertex array of our own: "core" contexts don't draw from the app's memory, and what the core
    // left in its own stays as it was.
    explicit Corners(Video& video) : video(video) {
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vertexArray);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &arrayBuffer);
        if (video.vertexArray == 0) {
            glGenVertexArrays(1, &video.vertexArray);
            glGenBuffers(1, &video.vertexBuffer);
        }
        glBindVertexArray(video.vertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, video.vertexBuffer);
    }
    ~Corners() {
        glBindVertexArray(GLuint(vertexArray));
        glBindBuffer(GL_ARRAY_BUFFER, GLuint(arrayBuffer));
    }

    void set(const ShaderChainEntry& shader, const std::array<float, 12>& vertices, const std::array<float, 12>& coordinates) {
        std::array<float, 24> both {};
        std::copy(vertices.begin(), vertices.end(), both.begin());
        std::copy(coordinates.begin(), coordinates.end(), both.begin() + 12);
        glBufferData(GL_ARRAY_BUFFER, sizeof(both), both.data(), GL_STREAM_DRAW);
        glVertexAttribPointer(shader.gvPositionHandle, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glVertexAttribPointer(shader.gvCoordinateHandle, 2, GL_FLOAT, GL_FALSE, 0, reinterpret_cast<const void*>(12 * sizeof(float)));
    }

private:
    Video& video;
    GLint vertexArray = 0, arrayBuffer = 0;
};
#else
class Video::Corners {
public:
    explicit Corners(Video&) {}
    void set(const ShaderChainEntry& shader, const std::array<float, 12>& vertices, const std::array<float, 12>& coordinates) {
        glVertexAttribPointer(shader.gvPositionHandle, 2, GL_FLOAT, GL_FALSE, 0, vertices.data());
        glVertexAttribPointer(shader.gvCoordinateHandle, 2, GL_FLOAT, GL_FALSE, 0, coordinates.data());
    }
};
#endif

void Video::renderFrame(bool force) {
    // [force]: draw the last picture again even if it didn't change (fast-forward steps without a new
    // picture). Drawing nothing would show the screen's other buffer, an older picture (ghosting).
    if (!force && skipDuplicateFrames && !isDirty) return;
    isDirty = false;

    glDisable(GL_DEPTH_TEST);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (immersiveModeEnabled) {
        immersiveMode.renderBackground(
            videoLayout.getScreenWidth(),
            videoLayout.getScreenHeight(),
            videoLayout.getBackgroundVertices(),
            videoLayout.getRelativeForegroundBounds(),
            videoLayout.getFramebufferVertices().data(),
            renderer->getTexture()
        );
    }

    updateProgram();
    Corners corners(*this);
    for (int i = 0; i < shadersChain.size(); ++i) {
        auto shader = shadersChain[i];
        auto passData = renderer->getPassData(i);
        auto isLastPass = i == shadersChain.size() - 1;

        glBindFramebuffer(GL_FRAMEBUFFER, passData.framebuffer.value_or(0));

        glViewport(
            0,
            0,
            passData.width.value_or(videoLayout.getScreenWidth()),
            passData.height.value_or(videoLayout.getScreenHeight())
        );

        glUseProgram(shader.gProgram);

        const auto& vertices = isLastPass ? videoLayout.getForegroundVertices() : videoLayout.getFramebufferVertices();
        corners.set(shader, vertices, videoLayout.getTextureCoordinates());
        glEnableVertexAttribArray(shader.gvPositionHandle);
        glEnableVertexAttribArray(shader.gvCoordinateHandle);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, renderer->getTexture());
        glUniform1i(shader.gTextureHandle, 0);

        if (shader.gPreviousPassTextureHandle != -1 && passData.texture.has_value()) {
            glActiveTexture(GL_TEXTURE0 + 1);
            glBindTexture(GL_TEXTURE_2D, passData.texture.value());
            glUniform1i(shader.gPreviousPassTextureHandle, 1);
        }

        glUniform2f(shader.gTextureSizeHandle, getTextureWidth(), getTextureHeight());

        const float consoleScale = getConsoleScale();
        glUniform2f(shader.gConsoleSizeHandle, getTextureWidth() / consoleScale, getTextureHeight() / consoleScale);

        glUniform1f(shader.gScreenDensityHandle, getScreenDensity());

        glDrawArrays(GL_TRIANGLES, 0, 6);

        glDisableVertexAttribArray(shader.gvPositionHandle);
        glDisableVertexAttribArray(shader.gvCoordinateHandle);

        if (shader.gPreviousPassTextureHandle != -1 && passData.texture.has_value()) {
            glActiveTexture(GL_TEXTURE0 + 1);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, 0);

        glUseProgram(0);
    }
}

float Video::getScreenDensity() {
    return std::min(videoLayout.getScreenWidth() / getTextureWidth(), videoLayout.getScreenHeight() / getTextureHeight());
}

float Video::getConsoleScale() {
    const float width = getTextureWidth(), height = getTextureHeight();
    if (consoleSizes.empty() || width <= 0 || height <= 0) return 1;
    // Consoles with two screens have several layouts: the one with this picture's shape.
    auto difference = [&](const std::pair<float, float>& size) {
        return std::abs(std::log((width / height) / (size.first / size.second)));
    };
    const auto closest = std::min_element(consoleSizes.begin(), consoleSizes.end(), [&](const auto& a, const auto& b) {
        return difference(a) < difference(b);
    });
    return std::max(1.0F, std::round(height / closest->second));
}

float Video::getTextureWidth() {
    return renderer->lastFrameSize.first;
}

float Video::getTextureHeight() {
    return renderer->lastFrameSize.second;
}

void Video::onNewFrame(const void *data, unsigned width, unsigned height, size_t pitch) {
    if (data != nullptr) {
        renderer->onNewFrame(data, width, height, pitch);
        isDirty = true;
    }
}

void Video::updateScreenSize(unsigned width, unsigned height) {
    videoLayout.updateScreenSize(width, height);
}

void Video::updateViewportSize(Rect viewportRect) {
    videoLayout.updateViewportSize(viewportRect);
}

void Video::updateViewportAlignment(unsigned int viewportAlignment) {
    videoLayout.updateViewportAlignment(viewportAlignment);
}

void Video::updateRendererSize(unsigned int width, unsigned int height) {
    LOGD("Updating renderer size: %d x %d", width, height);
    renderer->updateRenderedResolution(width, height);
}

void Video::updateRotation(float rotation) {
    videoLayout.updateRotation(rotation);
}

Video::Video(
    RenderingOptions renderingOptions,
    ShaderManager::Config shaderConfig,
    bool bottomLeftOrigin,
    float rotation,
    bool skipDuplicateFrames,
    bool immersiveModeEnabled,
    Rect viewportRect,
    ImmersiveMode::Config immersiveModeConfig,
    unsigned int viewportAlignment
) :
    requestedShaderConfig(std::move(shaderConfig)),
    skipDuplicateFrames(skipDuplicateFrames),
    immersiveModeEnabled(immersiveModeEnabled),
    immersiveMode(immersiveModeConfig),
    videoLayout(bottomLeftOrigin, rotation, viewportRect, viewportAlignment) {

    printGLString("Version", GL_VERSION);
    printGLString("Vendor", GL_VENDOR);
    printGLString("Renderer", GL_RENDERER);
    printGLString("Extensions", GL_EXTENSIONS);
    initializeGLESLogCallbackIfNeeded();

    LOGI("Initializing graphics");

    glViewport(0, 0, videoLayout.getScreenWidth(), videoLayout.getScreenHeight());

    glUseProgram(0);

    initializeRenderer(renderingOptions);
}

void Video::updateShaderType(ShaderManager::Config shaderConfig) {
    requestedShaderConfig = std::move(shaderConfig);
    // Lemuroid-S: shown right away, also when the game repeats its picture.
    isDirty = true;
}

void Video::initializeRenderer(RenderingOptions renderingOptions) {
    auto shaders = ShaderManager::getShader(requestedShaderConfig);

    if (renderingOptions.hardwareAccelerated) {
        renderer = std::make_unique<FramebufferRenderer>(
            renderingOptions.width,
            renderingOptions.height,
            renderingOptions.useDepth,
            renderingOptions.useStencil,
            std::move(shaders)
        );
    } else {
        if (renderingOptions.openglESVersion >= 3) {
            renderer = std::make_unique<ImageRendererES3>();
        } else {
            renderer = std::make_unique<ImageRendererES2>();
        }
    }

    renderer->setPixelFormat(renderingOptions.pixelFormat);
    updateProgram();
}

void Video::updateAspectRatio(float aspectRatio) {
    videoLayout.updateAspectRatio(aspectRatio);
}

} //namespace libretrodroid
