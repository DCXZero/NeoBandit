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

#ifndef LIBRETRODROID_LIBRETRODROID_H
#define LIBRETRODROID_LIBRETRODROID_H

#include <chrono>
#include <functional>
#include <atomic>


#include <string>
#include <vector>
#include <unordered_set>
#include <unordered_map>
#include <mutex>
#include <memory>
#include <optional>

#include "log.h"
#include "core.h"
#include "audio.h"
#include "video.h"
#include "fpssync.h"
#include "input.h"
#include "rumble.h"
#include "shadermanager.h"
#include "environment.h"
#include "utils/rect.h"

namespace libretrodroid {

class LibretroDroid {
public:
    static LibretroDroid& getInstance()
    {
        static LibretroDroid instance;
        return instance;
    }
    LibretroDroid(LibretroDroid const&) = delete;
    void operator=(LibretroDroid const&) = delete;

    void setViewport(Rect viewportRect);

private:
    LibretroDroid() {}

public:
    void setCheat(unsigned index, bool enabled, const std::string& code);
    void resetCheat();
    /**
     * NeoBandit: replaces the core's cheats with [codes], the cheats that are on, as RetroArch does:
     * a reset, then each code with index 0, 1, 2... and enabled = true. Cheats that are off are never
     * sent: some cores (mGBA, FCEUmm) ignore the enabled flag and would apply them anyway.
     */
    void setCheats(const std::vector<std::string>& codes);

    std::pair<int8_t*, size_t> serializeState();
    bool unserializeState(int8_t *data, size_t size);

    std::pair<int8_t *, size_t> serializeSRAM();
    // A copy of one of the core's memories (RETRO_MEMORY_*); empty when the core has none.
    std::vector<uint8_t> readMemory(unsigned id);
    bool unserializeSRAM(int8_t *data, size_t size);
    /**
     * NeoBandit: held while a core is created, loads a game or is unloaded, which happen on different
     * threads. Kept apart from coreLock, so nothing else waits for a slow load.
     */
    std::unique_lock<std::recursive_mutex> lockLoading() {
        return std::unique_lock<std::recursive_mutex>(loadingLock);
    }

    void keepGameBytes(std::unique_ptr<int8_t[]> bytes) { gameBytes = std::move(bytes); }

    void onSurfaceCreated();
    /** NeoBandit: the graphics card's driver crashed: everything is made again and the game goes on, after
     *  onSurfaceChanged(). [newContext]: makes OpenGL's. Throws if it still doesn't work; it can be tried again. */
    void remakeGraphics(const std::function<void()>& newContext = {});
#ifdef LEMUROID_VULKAN
    /** NeoBandit: before create(): games are drawn with Vulkan, on this window. */
    void useVulkan(std::shared_ptr<const struct VulkanWindow> window) { vulkanWindow = std::move(window); }
#endif
#ifdef LEMUROID_DIRECT3D
    /** NeoBandit: the same with Direct3D 11 or 12. Cores that draw with it only have 11. */
    void useDirect3D(std::shared_ptr<const struct Direct3DWindow> window) { direct3DWindow = std::move(window); }
#endif
    /** NeoBandit: before onSurfaceCreated(), which draws with these instead of its own; they may be used again after the game.
     *  Not for cores that draw with the same API: those take part in how theirs are made. */
    void useGraphics(std::shared_ptr<Graphics> ready) { readyGraphics = std::move(ready); }
    /** NeoBandit: once the game is loaded: false for OpenGL, which needs its context before
     *  onSurfaceCreated(). It is chosen by useVulkan(), but some cores only have OpenGL. */
    bool drawsWithVulkan() const;
    /** NeoBandit: the same for useDirect3D(). */
    bool drawsWithDirect3D() const;
    /** NeoBandit: to draw over the game's picture, from the thread that runs it. Null without a game. */
    Graphics* getGraphics() { return graphics.get(); }
    void onSurfaceChanged(unsigned int width, unsigned int height);
    /** NeoBandit: the window for Vulkan went away, or there is one again. From the drawing thread. */
    void setWindow(bool there);
    /** NeoBandit: after step(): shows its picture (but with OpenGL). False: the graphics card's driver crashed. */
    bool present();

    void create(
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
    );
    void resume();
    void step();
    /** NeoBandit: until it's time for the next step(), which also does it. Input read after it is as new as can be. */
    void waitForStep();
    /** NeoBandit: draws the last picture again without running the game (paused). */
    void redraw();
    /** NeoBandit: where the game's picture is on the screen (-1 to 1, y down). From the drawing thread. */
    VideoLayout::Bounds getPictureBounds();
    void pause();
    void destroy();

    void reset();

    void loadGameFromPath(const std::string &gamePath);
    void loadGameFromBytes(const int8_t *data, size_t size);
    /** The loaded core's info (valid extensions, whether it needs a file path...). */
    retro_system_info getSystemInfo();
    /** Loads a game the platform prepared. Throws if the core refuses it. */
    void loadGame(const retro_game_info& gameInfo);

    void onButton(unsigned int port, int retroId, bool pressed);
    void onKeyboardEvent(bool down, unsigned int keycode, unsigned int character);
    void onMotionEvent(unsigned int port, unsigned int source, float xAxis, float yAxis);
    void onTouchEvent(float xAxis, float yAxis);
    /** NeoBandit: what the touch controls hold (see Input::setTouchPad). From the UI thread. */
    void setTouchPad(uint32_t buttons, float leftX, float leftY, float rightX, float rightY);

    void refreshAspectRatio();
    float getAspectRatio();
    float getDisplayAspectRatio();

    bool requiresVideoRefresh() const;
    void clearRequiresVideoRefresh();

    std::vector<Variable> getVariables();
    void updateVariable(const Variable& variable);

    std::vector<std::vector<struct Controller>> getControllers();
    void setControllerType(unsigned int port, unsigned int type);

    int availableDisks();
    int currentDisk();
    void changeDisk(unsigned int index);

    void setRumbleEnabled(bool enabled);
    bool isRumbleEnabled() const;
    void handleRumbleUpdates(const std::function<void(int, float, float)> &handler);

    void setFrameSpeed(unsigned int speed);
    void setHalfFrameRate(bool enabled);
    /**
     * NeoBandit: the most pictures shown a second, for computers; the game keeps its speed. 0: every one.
     * [inFastForward]: how many fast-forward shows, if the device can and it's over 30. Otherwise about 30.
     */
    void setMaxFps(unsigned fps, unsigned inFastForward);
    void setScreenRefreshRate(float refreshRate);

    void setAudioEnabled(bool enabled);
    void setAudioVolume(float volume);
    void getFrameCounters(uint32_t* emulated, uint32_t* pictures, double* fps);

    void setShaderConfig(ShaderManager::Config shaderConfig);

    /** While a game runs, with what create() was told of how it looks. */
    void setImmersiveMode(bool enabled);

    void setViewportAlignment(unsigned int viewportAlignment);

    void resetGlobalVariables();

    // Handle callbacks
    void handleVideoRefresh(const void *data, unsigned width, unsigned height, size_t pitch);
    size_t handleAudioCallback(const int16_t* data, size_t frames);
    int16_t handleSetInputState(unsigned port, unsigned device, unsigned index, unsigned id);
    uintptr_t handleGetCurrentFrameBuffer();

private:
    void updateAudioSampleRateMultiplier();
    void freeVideo();
    float findDefaultAspectRatio(const retro_system_av_info &system_av_info);
    void afterGameLoad();
    void openAudio(const retro_system_timing& timing);
    /** NeoBandit: a new frame rate or sound rate during the game. On the emulation thread. */
    void applyTiming(const retro_system_timing& timing);

protected:
    static void callback_hw_video_refresh(const void *data, unsigned width, unsigned height, size_t pitch);
    static size_t callback_set_audio_sample_batch(const int16_t* data, size_t frames);
    static void callback_audio_sample(int16_t left, int16_t right);
    static int16_t callback_set_input_state(unsigned port, unsigned device, unsigned index, unsigned id);
    static uintptr_t callback_get_current_framebuffer();
    static void callback_retro_set_input_poll();

private:
    // Set from the UI thread, read on the emulation thread (this and the next atomics).
    std::atomic<unsigned int> frameSpeed { 1 };
    // NeoBandit: 30 fps mode: one picture every two frames.
    bool halfFrameRate = false;

    // NeoBandit: see setMaxFps. The pace of the pictures, and the game's frames owed to the next one.
    unsigned maxFps = 0, fastForwardFps = 0;
    std::unique_ptr<FPSSync> picturePace;
    /** The one that said when the next step is due. */
    bool pacedByPictures = false;
    double pictureRate = 0.0, framesOwed = 0.0;
    bool fastEnough = true;
    /** The pace is fast-forward's. */
    bool paceSpeeds = false;
    /** The frames of a step at that pace; 0: it isn't the one to follow now. */
    size_t pacedRuns(unsigned speed);
    void rebuildFpsSync();
    std::unique_ptr<FPSSync> newFpsSync(double fps) const;
    std::atomic<bool> audioEnabled { true };
    std::atomic<float> audioVolume { 1.0f };
    bool skipVideoForCurrentRun = false;
    // NeoBandit fast-forward pacing (see step()).
    static constexpr double FAST_FORWARD_PICTURE_SECONDS = 1.0 / 30.0;
    static constexpr std::chrono::microseconds FAST_FORWARD_PICTURE_INTERVAL{33333};
    std::chrono::steady_clock::time_point lastFastForwardPicture{};
    double fastForwardRunSeconds = 0.0;
    bool keptSkippedPicture = false;
    // NeoBandit: whether this step keeps a skipped run's picture to show at its end, and that
    // picture (a copy: the core's buffer is only valid during its callback). Uploaded once, after
    // the step's runs, instead of once per run.
    bool keepSkippedPictures = false;
    std::vector<uint8_t> skippedFrame;
    unsigned skippedFrameWidth = 0;
    unsigned skippedFrameHeight = 0;
    size_t skippedFramePitch = 0;

    // NeoBandit framerate counter: frames the core ran, and new pictures it produced for the screen.
    std::atomic<uint32_t> emulatedFrames { 0 };
    std::atomic<uint32_t> newPictures { 0 };
    // The core's normal framerate (e.g. 60.0988 for NES), used for the speed percentage.
    std::atomic<double> targetFps { 0.0 };
    bool preferLowLatencyAudio = false;
    std::atomic<bool> rumbleEnabled { false };

    ShaderManager::Config fragmentShaderConfig = ShaderManager::Config {
        ShaderManager::Type::SHADER_DEFAULT, { }
    };

    Rect viewportRect = Rect(0.0F, 0.0F, 1.0F, 1.0F);
    unsigned int viewportAlignment = V_ALIGN_CENTER;
    float screenRefreshRate = 60.0;
    int openglESVersion = 2;
    bool skipDuplicateFrames = false;
    bool immersiveModeEnabled = false;
    ImmersiveMode::Config immersiveModeConfig {};

    float defaultAspectRatio = 1.0;
    bool dirtyVideo = false;

    std::mutex coreLock;
    std::recursive_mutex loadingLock;
    // Guards replacing [audio]; the sound itself never waits for it. Taken after coreLock.
    std::mutex audioLock;
    bool audioRunning = false;
    double coreSampleRate = 0.0;
    // The core accepted a game (retro_unload_game is only for those).
    bool gameLoaded = false;

    // NeoBandit: cheat codes stay alive while set (cores may keep the pointer they are given).
    std::unordered_map<unsigned, std::string> cheatCodes;

    std::unique_ptr<Core> core;
    // NeoBandit: a game loaded from memory, kept while the core runs it.
    std::unique_ptr<int8_t[]> gameBytes;
    // The same for a game read from a path.
    std::unique_ptr<char[]> gameContents;
    std::string gameFilePath;
    std::unique_ptr<Audio> audio;
    // NeoBandit: what the video draws with; it goes after it.
    std::shared_ptr<Graphics> graphics, readyGraphics;
    /** While showing, which waits for the screen: apart from coreLock, or others would never get that one. After it. */
    std::mutex showLock;
    std::shared_ptr<const struct VulkanWindow> vulkanWindow;
    std::shared_ptr<const struct Direct3DWindow> direct3DWindow;
    std::unique_ptr<Video> video;
    std::unique_ptr<FPSSync> fpsSync;
    /** Never replaced: the UI thread presses buttons at any time. */
    Input input;
    /** Where the game picture is, for touches (from the UI thread); as of the last step. */
    std::mutex pictureLock;
    VideoLayout::Bounds picture;
    std::unique_ptr<Rumble> rumble;
};

} //namespace libretrodroid

#endif //LIBRETRODROID_LIBRETRODROID_H
