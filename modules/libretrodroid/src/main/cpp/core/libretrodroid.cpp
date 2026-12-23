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

#include <stdexcept>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <cmath>

#include "gl.h"

#include <string>
#include <utility>
#include <vector>
#include <unordered_set>

#include "libretrodroid.h"
#include "utils/libretrodroidexception.h"
#include "log.h"
#include "core.h"
#include "audio.h"
#include "video.h"
#include "renderers/renderer.h"
#include "fpssync.h"
#include "input.h"
#include "rumble.h"
#include "shadermanager.h"
#include "environment.h"
#include "renderers/es3/framebufferrenderer.h"
#include "renderers/es2/imagerendereres2.h"
#include "renderers/es3/imagerendereres3.h"
#include "utils/utils.h"
#include "utils/rect.h"
#include "errorcodes.h"

namespace libretrodroid {

/** Bytes kept after a save state for cores that use more than they said. */
static constexpr size_t STATE_PADDING = 1024;
static constexpr size_t MAX_PADDED_STATE = 1024 * 1024;

uintptr_t LibretroDroid::callback_get_current_framebuffer() {
    return LibretroDroid::getInstance().handleGetCurrentFrameBuffer();
}

void LibretroDroid::callback_hw_video_refresh(
    const void *data,
    unsigned width,
    unsigned height,
    size_t pitch
) {
    LOGD("hw video refresh callback called %i %i", width, height);
    LibretroDroid::getInstance().handleVideoRefresh(data, width, height, pitch);
}

void LibretroDroid::callback_audio_sample(int16_t left, int16_t right) {
    // NeoBandit: cores that send their sound one sample at a time were silent.
    const int16_t frame[2] = { left, right };
    LibretroDroid::getInstance().handleAudioCallback(frame, 1);
}

size_t LibretroDroid::callback_set_audio_sample_batch(const int16_t *data, size_t frames) {
    return LibretroDroid::getInstance().handleAudioCallback(data, frames);
}

void LibretroDroid::callback_retro_set_input_poll() {
    LibretroDroid::getInstance().input.poll();
}

int16_t LibretroDroid::callback_set_input_state(
    unsigned int port,
    unsigned int device,
    unsigned int index,
    unsigned int id
) {
    return LibretroDroid::getInstance().handleSetInputState(port, device, index, id);
}

void LibretroDroid::updateAudioSampleRateMultiplier() {
    std::lock_guard<std::mutex> guard(audioLock);
    if (audio) {
        audio->setPlaybackSpeed(frameSpeed);
        audio->setVolume(audioVolume);
    }
}

// TODO... Do we really need this?
void LibretroDroid::resetGlobalVariables() {
    std::lock_guard<std::mutex> lock(coreLock);
    core = nullptr;
    gameLoaded = false;
    {
        std::lock_guard<std::mutex> guard(audioLock);
        audio = nullptr;
    }
    video = nullptr;
    fpsSync = nullptr;
    input.clear();
    {
        std::lock_guard<std::mutex> guard(pictureLock);
        picture = {};
    }
    rumble = nullptr;
}

int LibretroDroid::availableDisks() {
    return Environment::getInstance().getRetroDiskControlCallback() != nullptr
           ? Environment::getInstance().getRetroDiskControlCallback()->get_num_images()
           : 0;
}

int LibretroDroid::currentDisk() {
    return Environment::getInstance().getRetroDiskControlCallback() != nullptr
           ? Environment::getInstance().getRetroDiskControlCallback()->get_image_index()
           : 0;
}

void LibretroDroid::changeDisk(unsigned int index) {
    if (Environment::getInstance().getRetroDiskControlCallback() == nullptr) {
        LOGE("Cannot swap disk. This platform does not support it.");
        return;
    }

    if (index < 0 || index >= Environment::getInstance().getRetroDiskControlCallback()->get_num_images()) {
        LOGE("Requested image index is not valid.");
        return;
    }

    if (Environment::getInstance().getRetroDiskControlCallback()->get_image_index() != index) {
        Environment::getInstance().getRetroDiskControlCallback()->set_eject_state(true);
        Environment::getInstance().getRetroDiskControlCallback()->set_image_index((unsigned) index);
        Environment::getInstance().getRetroDiskControlCallback()->set_eject_state(false);
    }
}

void LibretroDroid::updateVariable(const Variable& variable) {
    Environment::getInstance().updateVariable(variable.key, variable.value);
}

std::vector<Variable> LibretroDroid::getVariables() {
    return Environment::getInstance().getVariables();
}

std::vector<std::vector<struct Controller>> LibretroDroid::getControllers() {
    return Environment::getInstance().getControllers();
}

void LibretroDroid::setControllerType(unsigned int port, unsigned int type) {
    std::lock_guard<std::mutex> lock(coreLock);
    if (core) core->retro_set_controller_port_device(port, type);
}

bool LibretroDroid::unserializeState(int8_t *data, size_t size) {
    std::lock_guard<std::mutex> lock(coreLock);

    if (!core || size == 0) return false;

    // NeoBandit: FinalBurn Neo reads its states without checking them. One made by a version that
    // keeps other data in them (November 2026 added some for the sound chips) went to the wrong places
    // and crashed the game. A state that fits has the size the core would save now.
    retro_system_info info {};
    core->retro_get_system_info(&info);
    if (info.library_name != nullptr && std::strncmp(info.library_name, "FinalBurn Neo", 13) == 0) {
        const size_t expected = core->retro_serialize_size();
        if (size != expected) {
            LOGE("Save state refused: %zu bytes, this version of the core uses %zu", size, expected);
            return false;
        }
    }
    // Big states aren't copied: that would need twice their memory.
    if (size > MAX_PADDED_STATE) return core->retro_unserialize(data, size);
    // With zeros after it, for the same cores as in serializeState.
    std::vector<int8_t> padded(size + STATE_PADDING);
    std::memcpy(padded.data(), data, size);
    return core->retro_unserialize(padded.data(), size);
}

bool LibretroDroid::unserializeSRAM(int8_t* data, size_t size) {
    std::lock_guard<std::mutex> lock(coreLock);

    if (!core) return false;
    size_t sramSize = core->retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    void *sramState = core->retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);

    if (sramState == nullptr) {
        LOGE("Cannot load SRAM: nullptr in retro_get_memory_data");
        return false;
    }

    if (size > sramSize) {
        // NeoBandit: some emulators (e.g. Pizza Boy) store extra data after the save itself.
        // Like RetroArch, load the part that fits instead of refusing the save.
        LOGI("SRAM file larger than the game's save memory (%zu > %zu): loading the first part", size, sramSize);
        size = sramSize;
    }

    memcpy(sramState, data, size);

    return true;
}

std::vector<uint8_t> LibretroDroid::readMemory(unsigned id) {
    std::lock_guard<std::mutex> lock(coreLock);
    if (!core) return {};
    auto* data = static_cast<const uint8_t*>(core->retro_get_memory_data(id));
    size_t size = core->retro_get_memory_size(id);
    if (data == nullptr) return {};
    return {data, data + size};
}

std::pair<int8_t*, size_t> LibretroDroid::serializeSRAM() {
    std::lock_guard<std::mutex> lock(coreLock);

    size_t size = core ? core->retro_get_memory_size(RETRO_MEMORY_SAVE_RAM) : 0;
    auto* source = core ? (int8_t*) core->retro_get_memory_data(RETRO_MEMORY_SAVE_RAM) : nullptr;
    if (source == nullptr) {
        // Some cores report a size before their save memory exists: nothing to save yet.
        size = 0;
    }
    auto* data = new int8_t[size];
    if (size > 0) {
        memcpy(data, source, size);
    }

    return std::pair(data, size);
}

void LibretroDroid::onSurfaceChanged(unsigned int width, unsigned int height) {
    LOGD("Performing libretrodroid onSurfaceChanged");
    std::lock_guard<std::mutex> lock(coreLock);
    // NeoBandit: not after the core was unloaded (see step()).
    if (video) video->updateScreenSize(width, height);
}

void LibretroDroid::onSurfaceCreated() {
    LOGD("Performing libretrodroid onSurfaceCreated");
    // Not while another thread unloads the core. The core's callbacks below take no lock.
    std::lock_guard<std::mutex> lock(coreLock);
    // NeoBandit: not after the core was unloaded (see step()).
    if (!core) return;

    struct retro_system_av_info system_av_info {};
    core->retro_get_system_av_info(&system_av_info);

    video = nullptr;

    Video::RenderingOptions renderingOptions {
        Environment::getInstance().isUseHwAcceleration(),
        system_av_info.geometry.base_width,
        system_av_info.geometry.base_height,
        Environment::getInstance().isUseDepth(),
        Environment::getInstance().isUseStencil(),
        openglESVersion,
        Environment::getInstance().getPixelFormat()
    };

    auto newVideo = new Video(
        renderingOptions,
        fragmentShaderConfig,
        Environment::getInstance().isBottomLeftOrigin(),
        Environment::getInstance().getScreenRotation(),
        skipDuplicateFrames,
        immersiveModeEnabled,
        viewportRect,
        immersiveModeConfig,
        viewportAlignment
    );

    video = std::unique_ptr<Video>(newVideo);
    // Also when the graphics context was lost during a game: nothing else sets the shape again.
    video->updateAspectRatio(getAspectRatio());

    if (Environment::getInstance().getHwContextReset() != nullptr) {
        Environment::getInstance().getHwContextReset()();
    }
}

void LibretroDroid::onMotionEvent(
    unsigned int port,
    unsigned int source,
    float xAxis,
    float yAxis
) {
    LOGD("Received motion event: %d %.2f, %.2f", source, xAxis, yAxis);
    input.onMotionEvent(port, source, xAxis, yAxis);
}

void LibretroDroid::onTouchEvent(float xAxis, float yAxis) {
    LOGD("Received touch event: %.2f, %.2f", xAxis, yAxis);
    // On the UI thread: the video itself belongs to the GL thread, which may be replacing it.
    VideoLayout::Bounds bounds;
    {
        std::lock_guard<std::mutex> guard(pictureLock);
        bounds = picture;
    }
    auto [x, y] = bounds.getRelativePosition(xAxis, yAxis);
    input.onMotionEvent(0, Input::MOTION_SOURCE_POINTER, x, y);
}

void LibretroDroid::setTouchPad(uint32_t buttons, float leftX, float leftY, float rightX, float rightY) {
    input.setTouchPad(buttons, leftX, leftY, rightX, rightY);
}

void LibretroDroid::onButton(unsigned int port, int retroId, bool pressed) {
    LOGD("Received button %d (pressed: %d)", retroId, pressed);
    input.onButton(port, retroId, pressed);
}

// Sends a key to the core's keyboard callback, if it registered one. Called on the emulation thread.
void LibretroDroid::onKeyboardEvent(bool down, unsigned int keycode, unsigned int character) {
    auto callback = Environment::getInstance().getKeyboardCallback();
    if (callback) {
        callback(down, keycode, character, 0);
    }
}

void LibretroDroid::create(
    unsigned int GLESVersion,
    const std::string& soFilePath,
    const std::string& systemDir,
    const std::string& savesDir,
    std::vector<Variable> variables,
    const ShaderManager::Config& shaderConfig,
    float refreshRate,
    bool lowLatencyAudio,
    bool enableVirtualFileSystem,
    bool enableMicrophone,
    bool duplicateFrames,
    std::optional<ImmersiveMode::Config> immersiveModeConfig,
    const std::string& language
) {
    LOGD("Performing libretrodroid create");

    auto loading = lockLoading();
    resetGlobalVariables();

    Environment::getInstance().initialize(systemDir, savesDir, &callback_get_current_framebuffer);
    Environment::getInstance().setLanguage(language);
    Environment::getInstance().setEnableVirtualFileSystem(enableVirtualFileSystem);
    Environment::getInstance().setEnableMicrophone(enableMicrophone);

    openglESVersion = GLESVersion;
    screenRefreshRate = refreshRate;
    skipDuplicateFrames = duplicateFrames;
    immersiveModeEnabled = GLESVersion >= 3 && immersiveModeConfig.has_value();
    this->immersiveModeConfig = immersiveModeConfig.value_or(ImmersiveMode::Config{});
    audioEnabled = true;
    audioVolume = 1.0f;
    frameSpeed = 1;
    halfFrameRate = false;
    maxFps = fastForwardFps = 0;
    picturePace = nullptr;

    core = std::make_unique<Core>(soFilePath);

    core->retro_set_video_refresh(&callback_hw_video_refresh);
    core->retro_set_environment(&Environment::callback_environment);
    core->retro_set_audio_sample(&callback_audio_sample);
    core->retro_set_audio_sample_batch(&callback_set_audio_sample_batch);
    core->retro_set_input_poll(&callback_retro_set_input_poll);
    core->retro_set_input_state(&callback_set_input_state);

    std::for_each(variables.begin(), variables.end(), [&](const Variable& v) {
        updateVariable(v);
    });

    core->retro_init();

    preferLowLatencyAudio = lowLatencyAudio;

    // HW accelerated cores are only supported on opengles 3.
    if (Environment::getInstance().isUseHwAcceleration() && openglESVersion < 3) {
        throw LibretroDroidError("OpenGL ES 3 is required for this Core", ERROR_GL_NOT_COMPATIBLE);
    }

    fragmentShaderConfig = shaderConfig;

    rumble = std::make_unique<Rumble>();
}

void LibretroDroid::loadGameFromPath(const std::string& gamePath) {
    LOGD("Performing libretrodroid loadGameFromPath");
    auto loading = lockLoading();
    struct retro_system_info system_info = getSystemInfo();

    // NeoBandit: the path and the contents live as long as the core runs the game, then are freed.
    gameFilePath = gamePath;
    struct retro_game_info game_info {};
    game_info.path = gameFilePath.c_str();
    game_info.meta = nullptr;

    if (system_info.need_fullpath) {
        game_info.data = nullptr;
        game_info.size = 0;
    } else {
        struct Utils::ReadResult file = Utils::readFileAsBytes(gamePath);
        gameContents.reset(file.data);
        game_info.data = file.data;
        game_info.size = file.size;
    }

    loadGame(game_info);
}

void LibretroDroid::loadGameFromBytes(const int8_t *data, size_t size) {
    LOGD("Performing libretrodroid loadGameFromBytes");
    auto loading = lockLoading();
    struct retro_system_info system_info = getSystemInfo();

    struct retro_game_info game_info {};
    game_info.path = nullptr;
    game_info.meta = nullptr;

    if (system_info.need_fullpath) {
        game_info.data = nullptr;
        game_info.size = 0;
    } else {
        game_info.data = data;
        game_info.size = size;
    }

    loadGame(game_info);
}

retro_system_info LibretroDroid::getSystemInfo() {
    // The player may have left while the game was about to load.
    if (!core) throw std::runtime_error("The core isn't loaded");
    struct retro_system_info system_info {};
    core->retro_get_system_info(&system_info);
    return system_info;
}

void LibretroDroid::loadGame(const retro_game_info& gameInfo) {
    auto loading = lockLoading();
    if (!core) throw std::runtime_error("The core isn't loaded");
    bool result = core->retro_load_game(&gameInfo);
    if (!result) {
        LOGE("Cannot load game. Leaving.");
        throw std::runtime_error("Cannot load game");
    }

    afterGameLoad();
}

void LibretroDroid::destroy() {
    // NeoBandit: leaving while the game loads (on the GL thread) waits for the core to finish:
    // unloading it in the middle crashed.
    auto loading = lockLoading();
    std::lock_guard<std::mutex> lock(coreLock);

    LOGD("Performing libretrodroid destroy");

    // core is null when create failed or destroy already ran (also called after errors).
    if (core) {
        // Only what was set up is taken down: a core may crash otherwise (after a failed load).
        if (video && Environment::getInstance().getHwContextDestroy() != nullptr) {
            Environment::getInstance().getHwContextDestroy()();
        }
        if (gameLoaded) core->retro_unload_game();
        gameLoaded = false;
        core->retro_deinit();
    }
    gameBytes = nullptr;
    gameContents = nullptr;

    video = nullptr;
    core = nullptr;
    rumble = nullptr;
    fpsSync = nullptr;
    {
        std::lock_guard<std::mutex> guard(audioLock);
        audio = nullptr;
    }

    Environment::getInstance().deinitialize();
}

void LibretroDroid::resume() {
    LOGD("Performing libretrodroid resume");

    input.reset();

    if (fpsSync) fpsSync->reset();
    {
        std::lock_guard<std::mutex> guard(audioLock);
        audioRunning = true;
        if (audio) audio->start();
    }
    refreshAspectRatio();
}

void LibretroDroid::pause() {
    LOGD("Performing libretrodroid pause");
    {
        std::lock_guard<std::mutex> guard(audioLock);
        audioRunning = false;
        if (audio) audio->stop();
    }

    input.reset();
}

namespace {

/**
 * NeoBandit: saves the GL state a hardware-rendered core left bound, resets what Video::renderFrame
 * relies on to defaults, and restores everything when it goes out of scope.
 */
class CoreGLStateGuard {
public:
    CoreGLStateGuard() {
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vertexArray);
        glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &arrayBuffer);
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFramebuffer);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFramebuffer);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
        for (GLint unit = 0; unit < UNITS; unit++) {
            glActiveTexture(GL_TEXTURE0 + unit);
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &textures[unit]);
            glGetIntegerv(GL_SAMPLER_BINDING, &samplers[unit]);
            glBindSampler(unit, 0);
        }
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_VIEWPORT, viewport);
        glGetBooleanv(GL_COLOR_WRITEMASK, colorMask);
        glGetFloatv(GL_COLOR_CLEAR_VALUE, clearColor);
        for (int i = 0; i < CAPS; i++) {
            enabled[i] = glIsEnabled(CAP_LIST[i]);
            glDisable(CAP_LIST[i]);
        }

#ifndef LEMUROID_DESKTOP_GL
        glBindVertexArray(0);
        // Vertex array 0's attributes, which renderFrame points at its own memory and turns off:
        // a core drawing with vertex array 0 relies on them staying as it left them.
        for (GLuint i = 0; i < ATTRIBS; i++) {
            Attrib& a = attribs[i];
            glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &a.enabled);
            glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_SIZE, &a.size);
            glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_TYPE, &a.type);
            glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_NORMALIZED, &a.normalized);
            glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &a.stride);
            glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_INTEGER, &a.integer);
            glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &a.buffer);
            glGetVertexAttribPointerv(i, GL_VERTEX_ATTRIB_ARRAY_POINTER, &a.pointer);
        }
#endif
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    }

    ~CoreGLStateGuard() {
#ifndef LEMUROID_DESKTOP_GL
        glBindVertexArray(0);
        for (GLuint i = 0; i < ATTRIBS; i++) {
            const Attrib& a = attribs[i];
            glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(a.buffer));
            if (a.integer) {
                glVertexAttribIPointer(i, a.size, a.type, a.stride, a.pointer);
            } else {
                glVertexAttribPointer(i, a.size, a.type, a.normalized ? GL_TRUE : GL_FALSE, a.stride, a.pointer);
            }
            if (a.enabled) glEnableVertexAttribArray(i); else glDisableVertexAttribArray(i);
        }
#endif
        glClearColor(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
        for (int i = 0; i < CAPS; i++) {
            if (enabled[i]) glEnable(CAP_LIST[i]);
        }
        glColorMask(colorMask[0], colorMask[1], colorMask[2], colorMask[3]);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        for (GLint unit = 0; unit < UNITS; unit++) {
            glActiveTexture(GL_TEXTURE0 + unit);
            glBindTexture(GL_TEXTURE_2D, textures[unit]);
            glBindSampler(unit, samplers[unit]);
        }
        glActiveTexture(activeTexture);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawFramebuffer);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, readFramebuffer);
        glUseProgram(program);
        glBindVertexArray(vertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, arrayBuffer);
    }

private:
    static constexpr int UNITS = 2;
    static constexpr int CAPS = 9;
    static constexpr GLenum CAP_LIST[CAPS] = {
        GL_BLEND, GL_SCISSOR_TEST, GL_STENCIL_TEST, GL_DEPTH_TEST, GL_CULL_FACE, GL_DITHER,
        GL_RASTERIZER_DISCARD, GL_SAMPLE_ALPHA_TO_COVERAGE, GL_POLYGON_OFFSET_FILL
    };
#ifndef LEMUROID_DESKTOP_GL
    // Enough for renderFrame's two attributes wherever its shaders put them.
    static constexpr GLuint ATTRIBS = 4;
    struct Attrib {
        GLint enabled = 0, size = 4, type = GL_FLOAT, normalized = 0, stride = 0, integer = 0, buffer = 0;
        void* pointer = nullptr;
    };
    Attrib attribs[ATTRIBS] = {};
#endif
    GLfloat clearColor[4] = {0.0f, 0.0f, 0.0f, 0.0f};

    GLint vertexArray = 0, arrayBuffer = 0, program = 0;
    GLint drawFramebuffer = 0, readFramebuffer = 0, activeTexture = GL_TEXTURE0;
    GLint textures[UNITS] = {}, samplers[UNITS] = {};
    GLint viewport[4] = {};
    GLboolean colorMask[4] = {GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE};
    GLboolean enabled[CAPS] = {};
};

} // namespace

void LibretroDroid::redraw() {
    std::lock_guard<std::mutex> lock(coreLock);
    if (!core || !video) return;
    if (video->rendersInVideoCallback()) {
        // As in step(): the core gets its OpenGL state back.
        CoreGLStateGuard guard;
        video->renderFrame(true);
    } else {
        video->renderFrame(true);
    }
}

VideoLayout::Bounds LibretroDroid::getPictureBounds() {
    std::lock_guard<std::mutex> lock(coreLock);
    return video ? video->getLayout().getBounds() : VideoLayout::Bounds {};
}

size_t LibretroDroid::pacedRuns(unsigned speed) {
    const double gameRate = targetFps.load() * speed;
    const unsigned most = speed > 1 ? fastForwardFps : maxFps;
    bool follow = most > 0 && gameRate > 0.0;
    if (follow && speed > 1) {
        // A device busy most of the time shows fewer pictures instead, to reach the speed.
        const double busy = fastForwardRunSeconds * gameRate;
        fastEnough = busy < (fastEnough ? 0.75 : 0.5);
        follow = most > 30 && fastEnough;
    } else {
        fastEnough = true;
        // One frame a second more or less isn't worth dropping any.
        follow = follow && most + 1.0 < gameRate;
    }
    if (!follow) {
        picturePace = nullptr;
        return 0;
    }

    double rate = std::min(double(most), gameRate);
    if (speed > 1) {
        // Always by the clock: the driver may have vertical sync turned off, and there would be no limit.
        if (screenRefreshRate > 1.0f) rate = std::min(rate, double(screenRefreshRate));
    } else if (screenRefreshRate > 1.0f && rate > screenRefreshRate - 1.0) {
        // More than the screen shows would be for nothing. Near its rate, the screen sets the pace.
        rate = std::min(double(screenRefreshRate), gameRate);
    }
    if (!picturePace || paceSpeeds != (speed > 1) || std::abs(pictureRate - rate) > 0.01) {
        pictureRate = rate;
        paceSpeeds = speed > 1;
        framesOwed = 0.0;
        picturePace = std::make_unique<FPSSync>(rate, speed > 1 ? 0.0 : screenRefreshRate);
    }
    // Too slow: it's better to skip those pictures, as in step().
    const unsigned late = std::min(picturePace->advanceFrames(), speed > 1 ? 1u : 2u);
    framesOwed += late * gameRate / rate;
    const auto runs = std::max(std::floor(framesOwed + 1e-6), 1.0);
    framesOwed -= runs;
    return static_cast<size_t>(runs);
}

void LibretroDroid::step() {
    std::lock_guard<std::mutex> lock(coreLock);

    // NeoBandit: the core can be unloaded before the view stops drawing (the game process unloads it
    // before ending, so cores write their files): no frame runs then.
    if (!core) return;

    LOGD("Stepping into retro_run()");

    // One value for the whole step: the UI thread changes it.
    const unsigned speed = frameSpeed;
    const bool fastForwarding = speed > 1;
    const size_t paced = pacedRuns(speed);

    unsigned frames = 1;
    if (paced > 0) {
        // The other one starts afresh when it's back.
        if (fpsSync) fpsSync->reset();
    } else if (fpsSync) {
        unsigned requestedFrames = fpsSync->advanceFrames();

        // If the application runs too slow it's better to just skip those frames.
        frames = std::min(requestedFrames, halfFrameRate ? 3u : 2u);
    }

    if (video) {
        std::lock_guard<std::mutex> guard(pictureLock);
        picture = video->getLayout().getBounds();
    }

    // NeoBandit frameskip: when fast-forwarding, only the last frame of a step gets a new picture,
    // and only when about 1/30 of a second has passed since the last one, so the game is shown at
    // about 30 fps whatever the speed (x2 to x8) and with or without 30 fps mode. All other frames
    // run with video disabled, which saves GPU work and battery. On steps without a new picture the
    // screen simply shows the previous one again.
    const auto stepStart = std::chrono::steady_clock::now();
    size_t totalRuns = frames * speed;
    bool showNewPicture = true;
    if (paced > 0) {
        totalRuns = paced;
    } else if (fastForwarding) {
        // No catch-up frames: fast-forward already runs as fast as it can, and multiplying them by
        // the speed made steps long, with few pictures far apart, on devices that can't reach it.
        const unsigned framesPerStep = halfFrameRate ? 2u : 1u;
        totalRuns = framesPerStep * speed;

        // A step takes about one picture's time (1/30 s): a device that can't reach the speed runs
        // fewer frames per step but still shows about 30 pictures a second. Steps running late start
        // the next one right away, so this costs no speed (with vsync pacing, a little at most).
        if (fastForwardRunSeconds > 0.0) {
            const auto fit = std::lround(FAST_FORWARD_PICTURE_SECONDS / fastForwardRunSeconds);
            totalRuns = std::clamp<size_t>(static_cast<size_t>(std::max(fit, 1L)), 1, totalRuns);
        }

        // Each one is due a whole interval after the last was: never over 30 a second, on any screen.
        const auto due = lastFastForwardPicture + FAST_FORWARD_PICTURE_INTERVAL;
        showNewPicture = stepStart >= due - std::chrono::milliseconds(4);
        if (showNewPicture) lastFastForwardPicture = stepStart - due < FAST_FORWARD_PICTURE_INTERVAL ? due : stepStart;
    }
    // The next fast-forward measures its speed afresh (another scene, or another game).
    if (!fastForwarding) fastForwardRunSeconds = 0.0;
    const uint32_t picturesBefore = newPictures.load();
    keptSkippedPicture = false;
    // Only a step that shows a picture needs one from its skipped runs (fast-forward steps between
    // pictures keep the previous one on screen).
    keepSkippedPictures = !fastForwarding || showNewPicture;
    for (size_t i = 0; i < totalRuns; i++) {
        // NeoBandit 30 fps mode: like fast-forward, only the last frame of each step is drawn.
        skipVideoForCurrentRun =
            (fastForwarding && (!showNewPicture || i + 1 < totalRuns)) ||
            ((paced > 0 || halfFrameRate) && !fastForwarding && i + 1 < totalRuns);
        Environment::getInstance().setVideoEnabled(!skipVideoForCurrentRun);
        input.startRun();
        core->retro_run();
        emulatedFrames++;
    }
    skipVideoForCurrentRun = false;
    Environment::getInstance().setVideoEnabled(true);

    if (fastForwarding) {
        const std::chrono::duration<double> spent = std::chrono::steady_clock::now() - stepStart;
        const double perRun = spent.count() / static_cast<double>(totalRuns);
        fastForwardRunSeconds = fastForwardRunSeconds > 0.0 ? fastForwardRunSeconds * 0.8 + perRun * 0.2 : perRun;
    }

    // While fast-forwarding, always put a picture on screen: if this step produced no new one,
    // draw the last one again (see Video::renderFrame).
    const bool gotNewPicture = newPictures.load() != picturesBefore;
    if (!gotNewPicture && keptSkippedPicture) {
        if (video && !skippedFrame.empty()) {
            video->onNewFrame(skippedFrame.data(), skippedFrameWidth, skippedFrameHeight, skippedFramePitch);
        }
        newPictures++;
    }
    skippedFrame.clear();
    if (video && !video->rendersInVideoCallback()) {
        video->renderFrame(fastForwarding && !gotNewPicture);
    } else if (video && !gotNewPicture) {
        // Hardware-rendered core, drawn outside its video callback: the GL state is the core's own
        // (its vertex array, buffers, samplers, blending...). Draw from a clean state and give the core
        // its state back, or the picture comes out wrong and the core's rendering breaks (3DS).
        CoreGLStateGuard guard;
        video->renderFrame(fastForwarding);
    }

    if (paced > 0) {
        picturePace->wait();
    } else if (fpsSync) {
        fpsSync->wait();
    }

    // NeoBandit: the game switched its frame rate or sound rate (PAL/NTSC, for one).
    retro_system_timing timing {};
    if (Environment::getInstance().takeUpdatedTiming(&timing)) applyTiming(timing);

    if (rumble && rumbleEnabled) {
        rumble->fetchFromEnvironment();
    }

    // Some games override the core geometry at runtime. These fields get updated in retro_run().
    if (video && Environment::getInstance().isGameGeometryUpdated()) {
        Environment::getInstance().clearGameGeometryUpdated();

        video->updateRendererSize(
            Environment::getInstance().getGameGeometryWidth(),
            Environment::getInstance().getGameGeometryHeight()
        );
        // A DS's screens put side by side during the game, for example.
        video->updateAspectRatio(getAspectRatio());

        dirtyVideo = true;
    }

    if (video && Environment::getInstance().isScreenRotationUpdated()) {
        Environment::getInstance().clearScreenRotationUpdated();

        video->updateRotation(Environment::getInstance().getScreenRotation());
    }
}

float LibretroDroid::getAspectRatio() {
    float gameAspectRatio = Environment::getInstance().retrieveGameSpecificAspectRatio();
    return gameAspectRatio > 0 ? gameAspectRatio : defaultAspectRatio;
}

float LibretroDroid::getDisplayAspectRatio() {
    // The video layout keeps this shape when it turns the picture (see VideoLayout).
    return getAspectRatio();
}

void LibretroDroid::refreshAspectRatio() {
    // From the UI thread too (resume), while the GL thread may be setting up the video.
    std::lock_guard<std::mutex> lock(coreLock);
    if (video) video->updateAspectRatio(getAspectRatio());
}

void LibretroDroid::setRumbleEnabled(bool enabled) {
    rumbleEnabled = enabled;
}

bool LibretroDroid::isRumbleEnabled() const {
    return rumbleEnabled;
}

void LibretroDroid::setHalfFrameRate(bool enabled) {
    std::lock_guard<std::mutex> lock(coreLock);
    if (halfFrameRate == enabled) return;
    halfFrameRate = enabled;
    rebuildFpsSync();
}

void LibretroDroid::setMaxFps(unsigned fps, unsigned inFastForward) {
    std::lock_guard<std::mutex> lock(coreLock);
    fastForwardFps = inFastForward;
    if (maxFps == fps) return;
    maxFps = fps;
    rebuildFpsSync();
}

/** NeoBandit: the display switched to another refresh rate while playing. */
void LibretroDroid::setScreenRefreshRate(float refreshRate) {
    std::lock_guard<std::mutex> lock(coreLock);
    if (std::abs(screenRefreshRate - refreshRate) < 0.5f) return;
    screenRefreshRate = refreshRate;
    rebuildFpsSync();
}

void LibretroDroid::rebuildFpsSync() {
    if (!fpsSync || targetFps.load() <= 0.0) return;
    fpsSync = newFpsSync(targetFps.load());
}

std::unique_ptr<FPSSync> LibretroDroid::newFpsSync(double fps) const {
    // Below the game's own rate only fast-forward uses it, by the clock: whether the screen
    // sets the pace can't be told from the few pictures of normal play.
    const bool byClock = maxFps > 0 && maxFps + 1.0 < fps;
    return std::make_unique<FPSSync>(fps, byClock ? 0.0 : screenRefreshRate, halfFrameRate ? 2u : 1u);
}

void LibretroDroid::setFrameSpeed(unsigned int speed) {
    frameSpeed = speed;
    updateAudioSampleRateMultiplier();
}

void LibretroDroid::getFrameCounters(uint32_t* emulated, uint32_t* pictures, double* fps) {
    *emulated = emulatedFrames.load();
    *pictures = newPictures.load();
    *fps = targetFps.load();
}

void LibretroDroid::setAudioVolume(float volume) {
    audioVolume = volume;
    std::lock_guard<std::mutex> guard(audioLock);
    if (audio) {
        audio->setVolume(volume);
    }
}

void LibretroDroid::setAudioEnabled(bool enabled) {
    audioEnabled = enabled;
}

void LibretroDroid::setShaderConfig(ShaderManager::Config shaderConfig) {
    fragmentShaderConfig = std::move(shaderConfig);
    if (video) {
        video->updateShaderType(fragmentShaderConfig);
    }
}

void LibretroDroid::setImmersiveMode(bool enabled) {
    immersiveModeEnabled = openglESVersion >= 3 && enabled;
    if (video) video->setImmersiveMode(immersiveModeEnabled);
}

void LibretroDroid::handleVideoRefresh(
    const void *data,
    unsigned int width,
    unsigned int height,
    size_t pitch
) {
    if (skipVideoForCurrentRun) {
        // Keep the core's latest picture, shown at the end of the step. Games drawing at 30 fps only
        // send one every other frame: dropping it could leave the screen frozen while they keep
        // landing on skipped runs (fast-forward, 30 fps mode).
        if (data == nullptr || !video || !keepSkippedPictures) return;
        if (data == RETRO_HW_FRAME_BUFFER_VALID) {
            // Hardware-rendered: nothing is uploaded, the picture is already in the core's framebuffer.
            skippedFrame.clear();
            video->onNewFrame(data, width, height, pitch);
        } else {
            // A copy, uploaded once after the step's runs (see step()).
            const size_t size = Renderer::frameSize(
                width, height, pitch,
                Environment::getInstance().getPixelFormat() == RETRO_PIXEL_FORMAT_XRGB8888 ? 4 : 2
            );
            skippedFrame.resize(size);
            std::memcpy(skippedFrame.data(), data, size);
            skippedFrameWidth = width;
            skippedFrameHeight = height;
            skippedFramePitch = pitch;
        }
        keptSkippedPicture = true;
        return;
    }

    if (data != nullptr) {
        newPictures++;
    }

    if (video) {
        video->onNewFrame(data, width, height, pitch);

        if (video->rendersInVideoCallback()) {
            video->renderFrame();
        }
    }
}

size_t LibretroDroid::handleAudioCallback(const int16_t *data, size_t frames) {
    if (audio && audioEnabled) {
        audio->write(data, frames);
    }
    return frames;
}

int16_t LibretroDroid::handleSetInputState(
    unsigned int port,
    unsigned int device,
    unsigned int index,
    unsigned int id
) {
    return input.getInputState(port, device, index, id);
}

uintptr_t LibretroDroid::handleGetCurrentFrameBuffer() {
    if (video) {
        return video->getCurrentFramebuffer();
    }
    return 0;
}

void LibretroDroid::reset() {
    std::lock_guard<std::mutex> lock(coreLock);

    if (core) core->retro_reset();
}

std::pair<int8_t*, size_t> LibretroDroid::serializeState() {
    std::lock_guard<std::mutex> lock(coreLock);

    // NeoBandit: a core that can't save a state now (size 0, or retro_serialize failing) gives an
    // empty state, which the app treats as a failure, instead of a state full of garbage.
    size_t size = core ? core->retro_serialize_size() : 0;
    // Some cores write more than the size they gave: vecx goes 4 bytes over where long is 32 bits
    // (32-bit Android, Windows), which damaged the memory after the state.
    auto data = new int8_t[size + STATE_PADDING]();

    if (size == 0 || !core->retro_serialize(data, size)) {
        LOGE("Cannot save state: the core gave no state");
        return std::pair(data, (size_t) 0);
    }

    return std::pair(data, size);
}

void LibretroDroid::resetCheat() {
    std::lock_guard<std::mutex> lock(coreLock);
    if (!core) return;

    core->retro_cheat_reset();
    cheatCodes.clear();
}

void LibretroDroid::setCheat(unsigned index, bool enabled, const std::string& code) {
    std::lock_guard<std::mutex> lock(coreLock);
    if (!core) return;

    auto& stored = cheatCodes[index];
    stored = code;
    core->retro_cheat_set(index, enabled, stored.c_str());
}

void LibretroDroid::setCheats(const std::vector<std::string>& codes) {
    std::lock_guard<std::mutex> lock(coreLock);
    if (!core) return;

    core->retro_cheat_reset();
    cheatCodes.clear();
    unsigned index = 0;
    for (const auto& code : codes) {
        if (code.empty()) continue;
        auto& stored = cheatCodes[index];
        stored = code;
        core->retro_cheat_set(index, true, stored.c_str());
        index++;
    }
}

bool LibretroDroid::requiresVideoRefresh() const {
    return dirtyVideo;
}

void LibretroDroid::clearRequiresVideoRefresh() {
    dirtyVideo = false;
}

void LibretroDroid::afterGameLoad() {
    gameLoaded = true;
    // Whatever the core said while loading is in the values it gives now.
    retro_system_timing early {};
    Environment::getInstance().takeUpdatedTiming(&early);

    struct retro_system_av_info system_av_info {};
    core->retro_get_system_av_info(&system_av_info);

    // NeoBandit: the frame rate is stored first, so a refresh-rate change arriving now (see
    // rebuildFpsSync) never builds the frame pacing without it.
    targetFps = system_av_info.timing.fps;
    fpsSync = newFpsSync(system_av_info.timing.fps);

    openAudio(system_av_info.timing);

    defaultAspectRatio = findDefaultAspectRatio(system_av_info);
}

void LibretroDroid::openAudio(const retro_system_timing& timing) {
    double inputSampleRate = timing.sample_rate * fpsSync->getTimeStretchFactor();
    coreSampleRate = timing.sample_rate;
    {
        std::lock_guard<std::mutex> guard(audioLock);
        // The old output closes before the new one opens: some devices only give one.
        audio = nullptr;
        audio = std::make_unique<Audio>(
            (int32_t) std::lround(inputSampleRate),
            timing.fps,
            preferLowLatencyAudio
        );
    }
    updateAudioSampleRateMultiplier();
}

void LibretroDroid::applyTiming(const retro_system_timing& timing) {
    // Cores also send this when only the picture's size changed.
    const bool valid = timing.fps >= 1.0 && timing.fps <= 1000.0 && timing.sample_rate >= 1000.0;
    if (!valid || !fpsSync) return;
    if (std::abs(timing.fps - targetFps.load()) < 0.01 && std::abs(timing.sample_rate - coreSampleRate) < 1.0) return;

    LOGI("The game now runs at %f fps, sound at %f Hz", timing.fps, timing.sample_rate);
    targetFps = timing.fps;
    rebuildFpsSync();
    openAudio(timing);

    std::lock_guard<std::mutex> guard(audioLock);
    if (audioRunning) audio->start();
}

float LibretroDroid::findDefaultAspectRatio(const retro_system_av_info& system_av_info) {
    float result = system_av_info.geometry.aspect_ratio;
    // libretro: 0 or less means "use the picture's own shape".
    if (result <= 0 && system_av_info.geometry.base_height > 0) {
        result =
            (float) system_av_info.geometry.base_width / (float) system_av_info.geometry.base_height;
    }
    return result;
}

void LibretroDroid::handleRumbleUpdates(const std::function<void(int, float, float)> &handler) {
    if (rumble && rumbleEnabled) {
        rumble->handleRumbleUpdates(handler);
    }
}

void LibretroDroid::setViewport(Rect viewportRect) {
    this->viewportRect = viewportRect;

    if (video != nullptr) {
        video->updateViewportSize(viewportRect);
    }
}

void LibretroDroid::setViewportAlignment(unsigned int viewportAlignment) {
    this-> viewportAlignment = viewportAlignment;

    if (video) {
        this->video->updateViewportAlignment(viewportAlignment);
    }
}

} //namespace libretrodroid
