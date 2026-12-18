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
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <jni.h>

#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include <string>
#include <utility>
#include <vector>
#include <unordered_set>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <linux/memfd.h>
#include <sys/system_properties.h>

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
#include "utils/javautils.h"
#include "environment.h"
#include "renderers/es3/framebufferrenderer.h"
#include "renderers/es2/imagerendereres2.h"
#include "renderers/es3/imagerendereres3.h"
#include "utils/utils.h"
#include "utils/rect.h"
#include "errorcodes.h"
#include "vfs/vfs.h"
#include "utils/zipreader.h"

namespace libretrodroid {

static std::string extractedDirectoryFor(const std::string& linkDirectory);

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
    LOGE("callback audio sample (left, right) has been called");
}

size_t LibretroDroid::callback_set_audio_sample_batch(const int16_t *data, size_t frames) {
    return LibretroDroid::getInstance().handleAudioCallback(data, frames);
}

void LibretroDroid::callback_retro_set_input_poll() {
    // Do nothing in here...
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
    if (audio) {
        audio->setPlaybackSpeed(frameSpeed);
        audio->setVolume(audioVolume);
    }
}

// TODO... Do we really need this?
void LibretroDroid::resetGlobalVariables() {
    core = nullptr;
    audio = nullptr;
    video = nullptr;
    fpsSync = nullptr;
    input = nullptr;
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
    core->retro_set_controller_port_device(port, type);
}

bool LibretroDroid::unserializeState(int8_t *data, size_t size) {
    std::lock_guard<std::mutex> lock(coreLock);

    if (!core || size == 0) return false;
    return core->retro_unserialize(data, size);
}

JNIEXPORT jboolean JNICALL LibretroDroid::unserializeSRAM(int8_t* data, size_t size) {
    std::lock_guard<std::mutex> lock(coreLock);

    if (!core) return false;
    size_t sramSize = core->retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    void *sramState = core->retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);

    if (sramState == nullptr) {
        LOGE("Cannot load SRAM: nullptr in retro_get_memory_data");
        return false;
    }

    if (size > sramSize) {
        // Lemuroid-S: some emulators (e.g. Pizza Boy) store extra data after the save itself.
        // Like RetroArch, load the part that fits instead of refusing the save.
        LOGI("SRAM file larger than the game's save memory (%zu > %zu): loading the first part", size, sramSize);
        size = sramSize;
    }

    memcpy(sramState, data, size);

    return true;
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
    // Lemuroid-S: not after the core was unloaded (see step()).
    if (video) video->updateScreenSize(width, height);
}

void LibretroDroid::onSurfaceCreated() {
    LOGD("Performing libretrodroid onSurfaceCreated");
    // Lemuroid-S: not after the core was unloaded (see step()).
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
    if (input) {
        input->onMotionEvent(port, source, xAxis, yAxis);
    }
}

void LibretroDroid::onTouchEvent(float xAxis, float yAxis) {
    LOGD("Received touch event: %.2f, %.2f", xAxis, yAxis);
    if (input && video) {
        auto [x, y] = video->getLayout().getRelativePosition(xAxis, yAxis);
        input->onMotionEvent(0, Input::MOTION_SOURCE_POINTER, x, y);
    }
}

void LibretroDroid::onKeyEvent(unsigned int port, int action, int keyCode) {
    LOGD("Received key event with action (%d) and keycode (%d)", action, keyCode);
    if (input) {
        input->onKeyEvent(port, action, keyCode);
    }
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
    struct retro_system_info system_info {};
    core->retro_get_system_info(&system_info);

    struct retro_game_info game_info {};
    game_info.path = Utils::cloneToCString(gamePath);
    game_info.meta = nullptr;

    if (system_info.need_fullpath) {
        game_info.data = nullptr;
        game_info.size = 0;
    } else {
        struct Utils::ReadResult file = Utils::readFileAsBytes(gamePath);
        game_info.data = file.data;
        game_info.size = file.size;
    }

    bool result = core->retro_load_game(&game_info);
    if (!result) {
        LOGE("Cannot load game. Leaving.");
        throw std::runtime_error("Cannot load game");
    }

    afterGameLoad();
}

void LibretroDroid::loadGameFromBytes(const int8_t *data, size_t size) {
    LOGD("Performing libretrodroid loadGameFromBytes");

    struct retro_system_info system_info {};
    core->retro_get_system_info(&system_info);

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

    bool result = core->retro_load_game(&game_info);
    if (!result) {
        LOGE("Cannot load game. Leaving.");
        throw std::runtime_error("Cannot load game");
    }

    afterGameLoad();
}

/**
 * Lemuroid-S: the single way games are loaded. The app opens every game file through Android's
 * folder access (Storage Access Framework) and hands over file descriptors; nothing is copied:
 *  - cores that take the game's contents (most cartridge systems) get them read from the descriptor;
 *  - cores that open files themselves through the libretro VFS get virtual paths;
 *  - cores that need a real file path get one: a named link to the open descriptor
 *    (<linkDirectory>/<real name> -> /proc/self/fd/N), so they see the original file name.
 *    If a link can't be opened, the file is copied there instead.
 */
void LibretroDroid::loadGameFromVirtualFiles(
    std::vector<VFSFile> virtualFiles,
    const std::string& linkDirectory,
    const std::string& archiveEntry,
    const std::string& contentUri,
    bool useVirtualFileSystem
) {
    LOGD("Performing libretrodroid loadGameFromVirtualFiles");
    struct retro_system_info system_info {};
    core->retro_get_system_info(&system_info);

    if (virtualFiles.empty()) {
        LOGE("Calling loadGameFromVirtualFiles without any file.");
        throw std::runtime_error("Calling loadGameFromVirtualFiles without any file.");
    }

    // Links and unpacked files from the previous game are no longer needed.
    std::string extractedDirectory = extractedDirectoryFor(linkDirectory);
    clearLinkDirectory(linkDirectory);
    clearLinkDirectory(extractedDirectory);

    bool singleFile = virtualFiles.size() == 1;

    // A ROM inside a zip (the zip is the only file; [archiveEntry] is the ROM's name in it).
    if (!archiveEntry.empty() && singleFile && !Utils::hasExtension(system_info.valid_extensions, "zip")) {
        std::string romName = archiveEntry.substr(archiveEntry.find_last_of('/') + 1);
        std::string virtualDirectory = virtualFiles[0].getFileName();
        virtualDirectory = virtualDirectory.substr(0, virtualDirectory.find_last_of('/') + 1);

        struct retro_game_info game_info {};
        game_info.meta = nullptr;
        if (!system_info.need_fullpath) {
            LOGI("Loading zipped game from memory");
            struct Utils::ReadResult file = ZipReader::readEntry(virtualFiles[0].getFD(), archiveEntry);
            game_info.path = Utils::cloneToCString(virtualDirectory + romName);
            game_info.data = file.data;
            game_info.size = file.size;
        } else {
            // The core needs a real file and can't read zips (Genesis Plus GX, PicoDrive): unpack it
            // into an in-memory file (nothing written to storage) and give the core a named link to
            // it. Only if the system has no in-memory files, unpack to a temporary file instead
            // (deleted when the next game starts).
            LOGI("Unpacking zipped game for a core that needs a file");
            mkdir(linkDirectory.c_str(), 0700);
            std::string path = linkDirectory + "/" + romName;
            if (!unpackToMemoryFile(virtualFiles[0].getFD(), archiveEntry, romName, path)) {
                LOGW("Unpacking %s to a temporary file", romName.c_str());
                unlink(path.c_str());
                mkdir(extractedDirectory.c_str(), 0700);
                path = extractedDirectory + "/" + romName;
                if (!ZipReader::extractEntry(virtualFiles[0].getFD(), archiveEntry, path)) {
                    throw std::runtime_error("Cannot unpack game");
                }
            }
            game_info.path = Utils::cloneToCString(path);
            game_info.data = nullptr;
            game_info.size = 0;
        }

        bool result = core->retro_load_game(&game_info);
        if (!result) {
            LOGE("Cannot load game. Leaving.");
            throw std::runtime_error("Cannot load game");
        }
        afterGameLoad();
        return;
    }
    bool readContents = !system_info.need_fullpath && singleFile;
    // Lemuroid-S: the VFS can be on only for saves in a saf:// folder (MAME 2003-Plus): the game is
    // then still given through file links.
    bool useVFS = !readContents && useVirtualFileSystem && Environment::getInstance().isVirtualFileSystemEnabled();

    struct retro_game_info game_info {};
    game_info.meta = nullptr;
    game_info.data = nullptr;
    game_info.size = 0;

    if (readContents) {
        LOGI("Loading game from memory");
        game_info.path = Utils::cloneToCString(virtualFiles[0].getFileName());
        struct Utils::ReadResult file = Utils::readFileDescriptorContents(virtualFiles[0].getFD());
        game_info.data = file.data;
        game_info.size = file.size;
    } else if (useVFS) {
        // Through Android's folder access (saf:// path) when possible: the core then also finds the
        // files next to the game (.bin tracks, parent romsets...). Otherwise the handed-over files.
        std::string safPath = contentUri.empty() ? "" : VFS::safPathForContentUri(contentUri);
        LOGI("Loading game through the virtual file system%s", safPath.empty() ? "" : " (folder access)");
        game_info.path = Utils::cloneToCString(safPath.empty() ? virtualFiles[0].getFileName() : safPath);
        VFS::getInstance().initialize(std::move(virtualFiles));
    } else {
        LOGI("Loading game through file links");
        game_info.path = Utils::cloneToCString(linkGameFiles(virtualFiles, linkDirectory));
        if (!system_info.need_fullpath) {
            struct Utils::ReadResult file = Utils::readFileDescriptorContents(virtualFiles[0].getFD());
            game_info.data = file.data;
            game_info.size = file.size;
        }
        linkedGameFiles = std::move(virtualFiles);
    }

    bool result = core->retro_load_game(&game_info);
    if (!result) {
        LOGE("Cannot load game. Leaving.");
        throw std::runtime_error("Cannot load game");
    }

    afterGameLoad();
}

static constexpr uint64_t MAX_MEMORY_FILE_SIZE = 64ull * 1024 * 1024;

/** Lemuroid-S: unpacked or copied game files go in "extracted", next to the "game-links" folder. */
static std::string extractedDirectoryFor(const std::string& linkDirectory) {
    size_t slash = linkDirectory.find_last_of('/');
    std::string parent = slash == std::string::npos ? "." : linkDirectory.substr(0, slash);
    return parent + "/extracted";
}

/**
 * Lemuroid-S: memfd_create is only on the app seccomp allow list from Android 11 (API 30); on older
 * releases the call can kill the process with SIGSYS instead of failing, so it isn't tried there.
 */
static bool memoryFilesSupported() {
    static const bool supported = [] {
        char value[PROP_VALUE_MAX] = {0};
        if (__system_property_get("ro.build.version.sdk", value) <= 0) return false;
        return atoi(value) >= 30;
    }();
    return supported;
}

bool LibretroDroid::unpackToMemoryFile(
    int zipFd,
    const std::string& entryName,
    const std::string& romName,
    const std::string& linkPath
) {
#ifdef __NR_memfd_create
    if (!memoryFilesSupported()) return false;
    // Big files (e.g. zipped disc images) would take too much memory on weak phones.
    if (ZipReader::entrySize(zipFd, entryName) > MAX_MEMORY_FILE_SIZE) return false;
    int memoryFd = static_cast<int>(syscall(__NR_memfd_create, romName.c_str(), MFD_CLOEXEC));
    if (memoryFd < 0) return false;
    try {
        ZipReader::extractEntryToDescriptor(zipFd, entryName, memoryFd);
    } catch (...) {
        close(memoryFd);
        throw;
    }
    std::string target = "/proc/self/fd/" + std::to_string(memoryFd);
    bool linked = symlink(target.c_str(), linkPath.c_str()) == 0;
    if (linked) {
        int test = open(linkPath.c_str(), O_RDONLY);
        linked = test >= 0;
        if (test >= 0) close(test);
    }
    if (!linked) {
        close(memoryFd);
        return false;
    }
    // Kept open (and so alive) for the whole game session.
    linkedGameFiles.emplace_back(VFSFile(linkPath, memoryFd));
    return true;
#else
    return false;
#endif
}

void LibretroDroid::clearLinkDirectory(const std::string& linkDirectory) {
    if (DIR* dir = opendir(linkDirectory.c_str())) {
        while (struct dirent* entry = readdir(dir)) {
            std::string name = entry->d_name;
            if (name == "." || name == "..") continue;
            unlink((linkDirectory + "/" + name).c_str());
        }
        closedir(dir);
    }
}

std::string LibretroDroid::linkGameFiles(std::vector<VFSFile>& files, const std::string& linkDirectory) {
    mkdir(linkDirectory.c_str(), 0700);

    auto nameOf = [](const VFSFile& file) {
        const std::string& virtualPath = file.getFileName();
        return virtualPath.substr(virtualPath.find_last_of('/') + 1);
    };

    // Named links to the open files (no copy). Files that belong together (e.g. .cue + .bin) must
    // sit in one folder, so if any link can't be opened, all files are copied instead.
    bool allLinked = true;
    for (auto& file : files) {
        std::string linkPath = linkDirectory + "/" + nameOf(file);
        std::string target = "/proc/self/fd/" + std::to_string(file.getFD());
        bool linked = symlink(target.c_str(), linkPath.c_str()) == 0;
        if (linked) {
            int test = open(linkPath.c_str(), O_RDONLY);
            linked = test >= 0;
            if (test >= 0) close(test);
        }
        if (!linked) {
            allLinked = false;
            break;
        }
    }
    if (allLinked) return linkDirectory + "/" + nameOf(files[0]);

    LOGW("Cannot link game files, copying them instead");
    clearLinkDirectory(linkDirectory);
    std::string extractedDirectory = extractedDirectoryFor(linkDirectory);
    mkdir(extractedDirectory.c_str(), 0700);
    for (auto& file : files) {
        std::string path = extractedDirectory + "/" + nameOf(file);
        if (!Utils::copyFileDescriptorToPath(file.getFD(), path)) {
            throw std::runtime_error("Cannot prepare game file " + nameOf(file));
        }
    }
    return extractedDirectory + "/" + nameOf(files[0]);
}

void LibretroDroid::destroy() {
    std::lock_guard<std::mutex> lock(coreLock);

    LOGD("Performing libretrodroid destroy");

    // core is null when create failed or destroy already ran (also called after errors).
    if (core) {
        if (Environment::getInstance().getHwContextDestroy() != nullptr) {
            Environment::getInstance().getHwContextDestroy()();
        }
        core->retro_unload_game();
    }
    gameBytes = nullptr;
    linkedGameFiles.clear();
    if (core) core->retro_deinit();

    video = nullptr;
    core = nullptr;
    rumble = nullptr;
    fpsSync = nullptr;
    audio = nullptr;

    Environment::getInstance().deinitialize();
    VFS::getInstance().deinitialize();
}

void LibretroDroid::resume() {
    LOGD("Performing libretrodroid resume");

    // The same Input is kept for the whole session: replacing it here raced with the GL thread.
    if (input) {
        input->reset();
    } else {
        input = std::make_unique<Input>();
    }

    if (fpsSync) fpsSync->reset();
    if (audio) audio->start();
    refreshAspectRatio();
}

void LibretroDroid::pause() {
    LOGD("Performing libretrodroid pause");
    if (audio) audio->stop();

    if (input) input->reset();
}

namespace {

/**
 * Lemuroid-S: saves the GL state a hardware-rendered core left bound, resets what Video::renderFrame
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
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    }

    ~CoreGLStateGuard() {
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
    // Enough for renderFrame's two attributes wherever its shaders put them.
    static constexpr GLuint ATTRIBS = 4;
    struct Attrib {
        GLint enabled = 0, size = 4, type = GL_FLOAT, normalized = 0, stride = 0, integer = 0, buffer = 0;
        void* pointer = nullptr;
    };
    Attrib attribs[ATTRIBS] = {};
    GLfloat clearColor[4] = {0.0f, 0.0f, 0.0f, 0.0f};

    GLint vertexArray = 0, arrayBuffer = 0, program = 0;
    GLint drawFramebuffer = 0, readFramebuffer = 0, activeTexture = GL_TEXTURE0;
    GLint textures[UNITS] = {}, samplers[UNITS] = {};
    GLint viewport[4] = {};
    GLboolean colorMask[4] = {GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE};
    GLboolean enabled[CAPS] = {};
};

} // namespace

void LibretroDroid::step() {
    std::lock_guard<std::mutex> lock(coreLock);

    // Lemuroid-S: the core can be unloaded before the view stops drawing (the game process unloads it
    // before ending, so cores write their files): no frame runs then.
    if (!core) return;

    LOGD("Stepping into retro_run()");

    unsigned frames = 1;
    if (fpsSync) {
        unsigned requestedFrames = fpsSync->advanceFrames();

        // If the application runs too slow it's better to just skip those frames.
        frames = std::min(requestedFrames, halfFrameRate ? 3u : 2u);
    }

    // Lemuroid-S frameskip: when fast-forwarding, only the last frame of a step gets a new picture,
    // and only when about 1/30 of a second has passed since the last one, so the game is shown at
    // about 30 fps whatever the speed (x2 to x8) and with or without 30 fps mode. All other frames
    // run with video disabled, which saves GPU work and battery. On steps without a new picture the
    // screen simply shows the previous one again.
    const bool fastForwarding = frameSpeed > 1;
    const auto stepStart = std::chrono::steady_clock::now();
    size_t totalRuns = frames * frameSpeed;
    bool showNewPicture = true;
    if (fastForwarding) {
        // No catch-up frames: fast-forward already runs as fast as it can, and multiplying them by
        // the speed made steps long, with few pictures far apart, on devices that can't reach it.
        const unsigned framesPerStep = halfFrameRate ? 2u : 1u;
        totalRuns = framesPerStep * frameSpeed;

        // A step takes about one picture's time (1/30 s): a device that can't reach the speed runs
        // fewer frames per step but still shows about 30 pictures a second. Steps running late start
        // the next one right away, so this costs no speed (with vsync pacing, a little at most).
        if (fastForwardRunSeconds > 0.0) {
            const auto fit = std::lround(FAST_FORWARD_PICTURE_SECONDS / fastForwardRunSeconds);
            totalRuns = std::clamp<size_t>(static_cast<size_t>(std::max(fit, 1L)), 1, totalRuns);
        }

        showNewPicture = stepStart - lastFastForwardPicture >= FAST_FORWARD_PICTURE_INTERVAL;
        if (showNewPicture) lastFastForwardPicture = stepStart;
    } else {
        // The next fast-forward measures its speed afresh (another scene, or another game).
        fastForwardRunSeconds = 0.0;
    }
    const uint32_t picturesBefore = newPictures.load();
    keptSkippedPicture = false;
    // Only a step that shows a picture needs one from its skipped runs (fast-forward steps between
    // pictures keep the previous one on screen).
    keepSkippedPictures = !fastForwarding || showNewPicture;
    for (size_t i = 0; i < totalRuns; i++) {
        // Lemuroid-S 30 fps mode: like fast-forward, only the last frame of each step is drawn.
        skipVideoForCurrentRun =
            (fastForwarding && (!showNewPicture || i + 1 < totalRuns)) ||
            (!fastForwarding && halfFrameRate && i + 1 < totalRuns);
        Environment::getInstance().setVideoEnabled(!skipVideoForCurrentRun);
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

    if (fpsSync) {
        fpsSync->wait();
    }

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

/** Lemuroid-S: the display switched to another refresh rate while playing. */
void LibretroDroid::setScreenRefreshRate(float refreshRate) {
    std::lock_guard<std::mutex> lock(coreLock);
    if (std::abs(screenRefreshRate - refreshRate) < 0.5f) return;
    screenRefreshRate = refreshRate;
    rebuildFpsSync();
}

void LibretroDroid::rebuildFpsSync() {
    if (!fpsSync || targetFps.load() <= 0.0) return;
    fpsSync = std::make_unique<FPSSync>(targetFps.load(), screenRefreshRate, halfFrameRate ? 2u : 1u);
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
            const size_t size = pitch * height;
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
    if (input) {
        return input->getInputState(port, device, index, id);
    }
    return 0;
}

uintptr_t LibretroDroid::handleGetCurrentFrameBuffer() {
    if (video) {
        return video->getCurrentFramebuffer();
    }
    return 0;
}

void LibretroDroid::reset() {
    std::lock_guard<std::mutex> lock(coreLock);

    core->retro_reset();
}

std::pair<int8_t*, size_t> LibretroDroid::serializeState() {
    std::lock_guard<std::mutex> lock(coreLock);

    // Lemuroid-S: a core that can't save a state now (size 0, or retro_serialize failing) gives an
    // empty state, which the app treats as a failure, instead of a state full of garbage.
    size_t size = core ? core->retro_serialize_size() : 0;
    auto data = new int8_t[size];

    if (size == 0 || !core->retro_serialize(data, size)) {
        LOGE("Cannot save state: the core gave no state");
        return std::pair(data, (size_t) 0);
    }

    return std::pair(data, size);
}

void LibretroDroid::resetCheat() {
    std::lock_guard<std::mutex> lock(coreLock);

    core->retro_cheat_reset();
    cheatCodes.clear();
}

void LibretroDroid::setCheat(unsigned index, bool enabled, const std::string& code) {
    std::lock_guard<std::mutex> lock(coreLock);

    auto& stored = cheatCodes[index];
    stored = code;
    core->retro_cheat_set(index, enabled, stored.c_str());
}

bool LibretroDroid::requiresVideoRefresh() const {
    return dirtyVideo;
}

void LibretroDroid::clearRequiresVideoRefresh() {
    dirtyVideo = false;
}

void LibretroDroid::afterGameLoad() {
    struct retro_system_av_info system_av_info {};
    core->retro_get_system_av_info(&system_av_info);

    // Lemuroid-S: the frame rate is stored first, so a refresh-rate change arriving now (see
    // rebuildFpsSync) never builds the frame pacing without it.
    targetFps = system_av_info.timing.fps;
    fpsSync = std::make_unique<FPSSync>(system_av_info.timing.fps, screenRefreshRate, halfFrameRate ? 2u : 1u);

    double inputSampleRate = system_av_info.timing.sample_rate * fpsSync->getTimeStretchFactor();

    audio = std::make_unique<Audio>(
        (int32_t) std::lround(inputSampleRate),
        system_av_info.timing.fps,
        preferLowLatencyAudio
    );

    updateAudioSampleRateMultiplier();

    defaultAspectRatio = findDefaultAspectRatio(system_av_info);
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
