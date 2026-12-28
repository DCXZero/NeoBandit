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

// NeoBandit headless runner: runs a libretro core through the portable engine (core/) with an
// offscreen OpenGL ES context and no sound card, then checks what came out: pictures, sound, input,
// save states and save memory. Exit code 0 when every requested check passes.
//
//   lemuroid-headless --core fceumm_libretro.so --game game.nes --frames 600
//     --press 120:a:30 --expect-picture --expect-audio --check-state --screenshot out.ppm
//
// Run it with no arguments for the full option list.

#ifndef _WIN32
#include <EGL/egl.h>
#include <EGL/eglext.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "gl.h"
#include "graphics/vulkan/vulkanapi.h"
#ifdef LEMUROID_DIRECT3D
#include "graphics/direct3d/direct3dwindow.h"
#endif
#include "libretro.h"
#include "libretrodroid.h"
#include "headlessaudio.h"

using libretrodroid::LibretroDroid;
using libretrodroid::HeadlessAudioOutput;

namespace {

struct Press {
    unsigned frame = 0;
    unsigned duration = 1;
    unsigned port = 0;
    int button = 0;
    /** A touch pressed and let go before the core sees the frame (--tap). */
    bool tap = false;
};

struct Options {
    std::string core;
    std::optional<std::string> game;
    std::string systemDir = ".";
    std::string savesDir = ".";
    unsigned frames = 300;
    unsigned width = 640;
    unsigned height = 480;
    unsigned glesVersion = 3;
    bool vulkan = false;
    /** 11 or 12; 0: no. */
    int direct3D = 0;
    libretrodroid::ShaderManager::Type shader = libretrodroid::ShaderManager::Type::SHADER_DEFAULT;
    std::vector<Variable> variables;
    std::vector<Press> presses;
    std::vector<std::pair<unsigned, unsigned>> controllers;
    std::vector<std::string> cheats;
    std::optional<std::pair<unsigned, int>> expectSram;
    std::vector<std::pair<unsigned, int>> expectRam;
    unsigned speed = 1;
    unsigned maxFps = 0;
    /** 0: as maxFps. */
    unsigned fastForwardFps = 0;
    unsigned pace() const { return speed > 1 && fastForwardFps > 0 ? fastForwardFps : maxFps; }
    std::optional<unsigned> newSurface, loseGraphics;
    bool minimized = false;
    std::vector<std::pair<unsigned, libretrodroid::ShaderManager::Type>> newShaders;
    std::optional<std::string> refusedState;
    std::optional<unsigned> expectFps;
    std::optional<unsigned> expectDisks;
    std::optional<float> expectShape;
    std::optional<std::string> screenshot;
    bool skipDuplicates = false;
    bool immersive = false;
    std::optional<std::string> sramIn;
    std::optional<std::string> sramOut;
    std::optional<std::string> stateOut;
    bool expectPicture = false;
    bool expectAudio = false;
    bool expectInput = false;
    bool checkState = false;
    bool checkSram = false;
};

[[noreturn]] void usage(const char* error) {
    if (error != nullptr) std::fprintf(stderr, "error: %s\n\n", error);
    std::fprintf(stderr,
        "usage: lemuroid-headless --core CORE.so [options]\n"
        "  --game PATH            content to load (none: the core runs without a game)\n"
        "  --frames N             frames to run (default 300)\n"
        "  --size WxH             screen size (default 640x480)\n"
        "  --gles 2|3             OpenGL ES version given to the engine (default 3)\n"
        "  --shader NAME          default crt lcd sharp cut cut2 cut3 scale2x (default: default)\n"
        "  --speed N              fast-forward speed (default 1)\n"
        "  --max-fps N            fewer pictures a second, or more in fast-forward; checks how many there are\n"
        "  --new-surface F        before frame F, the screen is made again as after a lost graphics context\n"
        "  --new-shader F:NAME    before frame F, the video filter changes, repeatable\n"
        "  --refused-state FILE   fail unless this save state is refused, before the first frame\n"
        "  --expect-fps N         fail unless the game ends at N frames per second (rounded)\n"
        "  --expect-disks N       fail unless the core offers N disks\n"
        "  --expect-shape RATIO   fail unless the picture ends RATIO times as wide as it's tall\n"
        "  --system DIR           system (BIOS) folder (default .)\n"
        "  --saves DIR            saves folder (default .)\n"
        "  --option KEY=VALUE     core option, repeatable\n"
        "  --press F:BUTTON[:N[:PORT]]  hold BUTTON from frame F for N frames (default 1), repeatable;\n"
        "                         buttons: a b x y l r l2 r2 l3 r3 start select up down left right\n"
        "  --controller PORT=TYPE  plugs that libretro device type in, as the apps do, repeatable\n"
        "  --tap F:BUTTON         taps the touch controls between frame F-1 and F, too short to be seen\n"
        "                         held (the engine must still count it), repeatable\n"
        "  --cheat CODE           turns on a cheat (libretro format, lines joined with +), repeatable\n"
        "  --expect-sram OFFSET=BYTE  fail unless save memory holds BYTE (hex) at OFFSET after the run\n"
        "  --expect-ram OFFSET=BYTE   the same for system RAM, OFFSET in hex (repeatable)\n"
        "  --skip-duplicates      a repeated picture isn't drawn again, as in the app\n"
        "  --immersive            the picture's colors around it\n"
        "  --minimized            shows only the first and last frames, and what isn't shown can't take up memory\n"
        "  --lose-graphics F      the graphics card's driver crashes at frame F, and the game must go on\n"
        "  --vulkan               draws with Vulkan (cores that only have OpenGL keep it)\n"
        "  --direct3d 11|12       the same with Direct3D, on Windows, which has no OpenGL here\n"
        "  --screenshot FILE.ppm  saves the last picture\n"
        "  --sram-in FILE         loads save memory before the first frame\n"
        "  --sram-out FILE        writes save memory after the last frame\n"
        "  --state-out FILE       writes a save state after the last frame\n"
        "  --expect-picture       fail unless the core drew pictures that are not all one colour\n"
        "  --expect-audio         fail unless the core produced sound that is not silence\n"
        "  --expect-input         fail unless the picture changes while a --press is held\n"
        "  --check-state          fail unless loading a state replays the same pictures\n"
        "  --check-sram           fail unless save memory reloads unchanged\n"
        "  LEMUROID_LOG=debug|info|warn|error sets the engine's log level (default warn).\n");
    std::exit(2);
}

int buttonId(const std::string& name) {
    static const std::map<std::string, int> ids = {
        { "a", RETRO_DEVICE_ID_JOYPAD_A }, { "b", RETRO_DEVICE_ID_JOYPAD_B },
        { "x", RETRO_DEVICE_ID_JOYPAD_X }, { "y", RETRO_DEVICE_ID_JOYPAD_Y },
        { "l", RETRO_DEVICE_ID_JOYPAD_L }, { "r", RETRO_DEVICE_ID_JOYPAD_R },
        { "l2", RETRO_DEVICE_ID_JOYPAD_L2 }, { "r2", RETRO_DEVICE_ID_JOYPAD_R2 },
        { "l3", RETRO_DEVICE_ID_JOYPAD_L3 }, { "r3", RETRO_DEVICE_ID_JOYPAD_R3 },
        { "start", RETRO_DEVICE_ID_JOYPAD_START }, { "select", RETRO_DEVICE_ID_JOYPAD_SELECT },
        { "up", RETRO_DEVICE_ID_JOYPAD_UP }, { "down", RETRO_DEVICE_ID_JOYPAD_DOWN },
        { "left", RETRO_DEVICE_ID_JOYPAD_LEFT }, { "right", RETRO_DEVICE_ID_JOYPAD_RIGHT },
    };
    auto it = ids.find(name);
    if (it == ids.end()) usage(("unknown button: " + name).c_str());
    return it->second;
}

libretrodroid::ShaderManager::Type shaderType(const std::string& name) {
    using Type = libretrodroid::ShaderManager::Type;
    static const std::map<std::string, Type> types = {
        { "default", Type::SHADER_DEFAULT }, { "crt", Type::SHADER_CRT }, { "lcd", Type::SHADER_LCD },
        { "sharp", Type::SHADER_SHARP }, { "cut", Type::SHADER_UPSCALE_CUT },
        { "cut2", Type::SHADER_UPSCALE_CUT2 }, { "cut3", Type::SHADER_UPSCALE_CUT3 },
        { "scale2x", Type::SHADER_SCALE2X },
    };
    auto it = types.find(name);
    if (it == types.end()) usage(("unknown shader: " + name).c_str());
    return it->second;
}

unsigned parseUnsigned(const std::string& text, const char* what) {
    try {
        size_t used = 0;
        unsigned long value = std::stoul(text, &used);
        if (used != text.size() || value > 1000000000UL) throw std::invalid_argument(what);
        return static_cast<unsigned>(value);
    } catch (const std::exception&) {
        usage((std::string("bad number for ") + what + ": " + text).c_str());
    }
}

std::vector<std::string> split(const std::string& text, char separator) {
    std::vector<std::string> parts;
    size_t start = 0;
    while (true) {
        size_t end = text.find(separator, start);
        parts.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos) return parts;
        start = end + 1;
    }
}

Options parseOptions(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        auto value = [&]() -> std::string {
            if (i + 1 >= argc) usage(("missing value for " + arg).c_str());
            return argv[++i];
        };
        if (arg == "--core") options.core = value();
        else if (arg == "--game") options.game = value();
        else if (arg == "--frames") options.frames = parseUnsigned(value(), "--frames");
        else if (arg == "--size") {
            auto parts = split(value(), 'x');
            if (parts.size() != 2) usage("--size takes WxH");
            options.width = std::max(1u, parseUnsigned(parts[0], "width"));
            options.height = std::max(1u, parseUnsigned(parts[1], "height"));
        }
        else if (arg == "--gles") {
            options.glesVersion = parseUnsigned(value(), "--gles");
            if (options.glesVersion != 2 && options.glesVersion != 3) usage("--gles takes 2 or 3");
        }
        else if (arg == "--max-fps") options.maxFps = parseUnsigned(value(), "--max-fps");
        else if (arg == "--fast-forward-fps") options.fastForwardFps = parseUnsigned(value(), "--fast-forward-fps");
        else if (arg == "--speed") options.speed = std::max(1u, parseUnsigned(value(), "--speed"));
        else if (arg == "--new-surface") options.newSurface = parseUnsigned(value(), "--new-surface");
        else if (arg == "--lose-graphics") options.loseGraphics = parseUnsigned(value(), "--lose-graphics");
        else if (arg == "--minimized") options.minimized = true;
        else if (arg == "--new-shader") {
            auto parts = split(value(), ':');
            if (parts.size() != 2) usage("--new-shader takes FRAME:NAME");
            options.newShaders.emplace_back(parseUnsigned(parts[0], "shader frame"), shaderType(parts[1]));
        }
        else if (arg == "--refused-state") options.refusedState = value();
        else if (arg == "--expect-fps") options.expectFps = parseUnsigned(value(), "--expect-fps");
        else if (arg == "--expect-disks") options.expectDisks = parseUnsigned(value(), "--expect-disks");
        else if (arg == "--expect-shape") options.expectShape = std::stof(value());
        else if (arg == "--shader") options.shader = shaderType(value());
        else if (arg == "--system") options.systemDir = value();
        else if (arg == "--saves") options.savesDir = value();
        else if (arg == "--option") {
            std::string option = value();
            size_t equals = option.find('=');
            if (equals == std::string::npos || equals == 0) usage("--option takes KEY=VALUE");
            Variable variable;
            variable.key = option.substr(0, equals);
            variable.value = option.substr(equals + 1);
            options.variables.push_back(variable);
        }
        else if (arg == "--press") {
            auto parts = split(value(), ':');
            if (parts.size() < 2 || parts.size() > 4) usage("--press takes FRAME:BUTTON[:FRAMES[:PORT]]");
            Press press;
            press.frame = parseUnsigned(parts[0], "press frame");
            press.button = buttonId(parts[1]);
            if (parts.size() > 2) press.duration = std::max(1u, parseUnsigned(parts[2], "press frames"));
            if (parts.size() > 3) press.port = parseUnsigned(parts[3], "press port");
            if (press.port > 3) usage("--press port is 0 to 3");
            options.presses.push_back(press);
        }
        else if (arg == "--tap") {
            auto parts = split(value(), ':');
            if (parts.size() != 2) usage("--tap takes FRAME:BUTTON");
            Press press;
            press.frame = parseUnsigned(parts[0], "tap frame");
            press.button = buttonId(parts[1]);
            press.duration = 2;
            press.tap = true;
            options.presses.push_back(press);
        }
        else if (arg == "--controller") {
            auto parts = split(value(), '=');
            if (parts.size() != 2) usage("--controller takes PORT=TYPE");
            options.controllers.emplace_back(parseUnsigned(parts[0], "port"), parseUnsigned(parts[1], "type"));
        }
        else if (arg == "--cheat") options.cheats.push_back(value());
        else if (arg == "--expect-sram") {
            auto parts = split(value(), '=');
            if (parts.size() != 2) usage("--expect-sram takes OFFSET=BYTE");
            try {
                options.expectSram = std::make_pair(parseUnsigned(parts[0], "offset"), std::stoi(parts[1], nullptr, 16));
            } catch (const std::exception&) {
                usage("--expect-sram takes OFFSET=BYTE (hex)");
            }
        }
        else if (arg == "--expect-ram") {
            auto parts = split(value(), '=');
            if (parts.size() != 2) usage("--expect-ram takes OFFSET=BYTE");
            try {
                options.expectRam.emplace_back(unsigned(std::stoul(parts[0], nullptr, 16)), std::stoi(parts[1], nullptr, 16));
            } catch (const std::exception&) {
                usage("--expect-ram takes OFFSET=BYTE (hex)");
            }
        }
        else if (arg == "--vulkan") options.vulkan = true;
        else if (arg == "--direct3d") options.direct3D = std::atoi(value().c_str());
        else if (arg == "--screenshot") options.screenshot = value();
        else if (arg == "--sram-in") options.sramIn = value();
        else if (arg == "--sram-out") options.sramOut = value();
        else if (arg == "--state-out") options.stateOut = value();
        else if (arg == "--immersive") options.immersive = true;
        else if (arg == "--skip-duplicates") options.skipDuplicates = true;
        else if (arg == "--expect-picture") options.expectPicture = true;
        else if (arg == "--expect-audio") options.expectAudio = true;
        else if (arg == "--expect-input") options.expectInput = true;
        else if (arg == "--check-state") options.checkState = true;
        else if (arg == "--check-sram") options.checkSram = true;
        else if (arg == "--help" || arg == "-h") usage(nullptr);
        else usage(("unknown option: " + arg).c_str());
    }
    if (options.core.empty()) usage("--core is required");
    if (options.frames == 0) usage("--frames must be at least 1");
    if (options.expectInput && options.presses.empty()) usage("--expect-input needs a --press");
    // The check compares with the picture before the press: there is none before frame 0.
    if (options.expectInput && std::any_of(options.presses.begin(), options.presses.end(),
                                           [](const Press& press) { return press.frame == 0; })) {
        usage("--expect-input needs presses from frame 1 on");
    }
    return options;
}

#ifdef _WIN32
#elif defined(LEMUROID_DESKTOP_GL)
constexpr EGLenum GL_API = EGL_OPENGL_API;
constexpr const char* GL_API_NAME = "OpenGL";
#else
constexpr EGLenum GL_API = EGL_OPENGL_ES_API;
constexpr const char* GL_API_NAME = "OpenGL ES";
#endif

} // namespace
/** The driver of all but OpenGL crashes (platform_headless.cpp). */
namespace libretrodroid { void loseGraphicsCard(); size_t usedMemory(); }
namespace {

#ifdef _WIN32
class OffscreenContext {
public:
    OffscreenContext(unsigned, unsigned, unsigned) { throw std::runtime_error("no OpenGL here"); }
};
#else
/** An offscreen OpenGL ES (or desktop OpenGL) context with a WxH pixel buffer as its screen (framebuffer 0). */
class OffscreenContext {
public:
    OffscreenContext(unsigned width, unsigned height, unsigned glesVersion) {
        auto getPlatformDisplay = reinterpret_cast<PFNEGLGETPLATFORMDISPLAYEXTPROC>(
            eglGetProcAddress("eglGetPlatformDisplayEXT"));
        if (getPlatformDisplay != nullptr) {
            display = getPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
        }
        if (display == EGL_NO_DISPLAY) display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (display == EGL_NO_DISPLAY || !eglInitialize(display, nullptr, nullptr)) {
            throw std::runtime_error("no EGL display");
        }
        if (!eglBindAPI(GL_API)) throw std::runtime_error(std::string("no ") + GL_API_NAME + " API");

        const EGLint configAttributes[] = {
            EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
            EGL_RENDERABLE_TYPE, GL_API == EGL_OPENGL_API ? EGL_OPENGL_BIT
                : glesVersion >= 3 ? EGL_OPENGL_ES3_BIT : EGL_OPENGL_ES2_BIT,
            EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
            EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8,
            EGL_NONE
        };
        EGLConfig config = nullptr;
        EGLint count = 0;
        if (!eglChooseConfig(display, configAttributes, &config, 1, &count) || count == 0) {
            throw std::runtime_error("no EGL config for an OpenGL ES pixel buffer");
        }
        const EGLint surfaceAttributes[] = {
            EGL_WIDTH, static_cast<EGLint>(width), EGL_HEIGHT, static_cast<EGLint>(height), EGL_NONE
        };
        surface = eglCreatePbufferSurface(display, config, surfaceAttributes);
        if (surface == EGL_NO_SURFACE) throw std::runtime_error("cannot create the pixel buffer");
#ifdef LEMUROID_DESKTOP_GL
        // Compatibility, as in the desktop apps (see core/desktopgl.h).
        const EGLint contextAttributes[] = {
            EGL_CONTEXT_MAJOR_VERSION, 4, EGL_CONTEXT_MINOR_VERSION, 3,
            EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_COMPATIBILITY_PROFILE_BIT, EGL_NONE
        };
#else
        const EGLint contextAttributes[] = {
            EGL_CONTEXT_MAJOR_VERSION, static_cast<EGLint>(glesVersion), EGL_NONE
        };
#endif
        context = eglCreateContext(display, config, EGL_NO_CONTEXT, contextAttributes);
        if (context == EGL_NO_CONTEXT) throw std::runtime_error("cannot create the OpenGL ES context");
        if (!eglMakeCurrent(display, surface, surface, context)) {
            throw std::runtime_error("cannot make the OpenGL ES context current");
        }
#ifdef LEMUROID_DESKTOP_GL
        libretrodroid::desktopgl::load();
#endif
    }

    ~OffscreenContext() {
        eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (context != EGL_NO_CONTEXT) eglDestroyContext(display, context);
        if (surface != EGL_NO_SURFACE) eglDestroySurface(display, surface);
        eglTerminate(display);
    }

    OffscreenContext(const OffscreenContext&) = delete;
    OffscreenContext& operator=(const OffscreenContext&) = delete;

private:
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLSurface surface = EGL_NO_SURFACE;
    EGLContext context = EGL_NO_CONTEXT;
};
#endif

/** The screen's pixels (RGBA, top row first). */
struct Picture {
    unsigned width = 0;
    unsigned height = 0;
    std::vector<uint8_t> rgba;

    static Picture read(libretrodroid::Graphics& graphics, unsigned width, unsigned height) {
        Picture picture { width, height, std::vector<uint8_t>(size_t(width) * height * 4) };
        graphics.readScreen({ 0, 0, width, height }, picture.rgba.data());
        return picture;
    }

    uint64_t hash() const {
        uint64_t result = 1469598103934665603ULL;
        for (uint8_t byte : rgba) {
            result = (result ^ byte) * 1099511628211ULL;
        }
        return result;
    }

    /** Distinct colours, up to [limit]. */
    size_t colours(size_t limit = 64) const {
        std::set<uint32_t> seen;
        for (size_t i = 0; i + 3 < rgba.size() && seen.size() < limit; i += 4) {
            seen.insert(uint32_t(rgba[i]) << 16 | uint32_t(rgba[i + 1]) << 8 | rgba[i + 2]);
        }
        return seen.size();
    }

    bool writePpm(const std::string& path) const {
        std::ofstream out(path, std::ios::binary);
        out << "P6\n" << width << " " << height << "\n255\n";
        for (unsigned row = 0; row < height; row++) {
            for (unsigned column = 0; column < width; column++) {
                const uint8_t* pixel = &rgba[(size_t(row) * width + column) * 4];
                out.write(reinterpret_cast<const char*>(pixel), 3);
            }
        }
        return bool(out);
    }
};

std::optional<std::vector<int8_t>> readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    return std::vector<int8_t>(std::istreambuf_iterator<char>(in), {});
}

bool writeFile(const std::string& path, const int8_t* data, size_t size) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(data), std::streamsize(size));
    return bool(out);
}

/** Owns what serializeState()/serializeSRAM() return. */
std::vector<int8_t> takeBytes(std::pair<int8_t*, size_t> result) {
    std::unique_ptr<int8_t[]> owner(result.first);
    return std::vector<int8_t>(result.first, result.first + result.second);
}

struct AudioStats {
    uint64_t frames = 0;
    uint64_t nonSilentSamples = 0;
    int peak = 0;
    double sumSquares = 0.0;

    void add(const std::vector<int16_t>& samples) {
        frames += samples.size() / 2;
        for (int16_t sample : samples) {
            int magnitude = std::abs(int(sample));
            if (magnitude > 0) nonSilentSamples++;
            peak = std::max(peak, magnitude);
            sumSquares += double(sample) * sample;
        }
    }

    double rms() const {
        return frames == 0 ? 0.0 : std::sqrt(sumSquares / double(frames * 2));
    }
};

class Runner {
public:
    explicit Runner(const Options& runOptions) : options(runOptions) {}

    int run() {
        auto& engine = LibretroDroid::getInstance();
        if (options.vulkan) engine.useVulkan(std::make_shared<libretrodroid::VulkanWindow>());
#ifdef LEMUROID_DIRECT3D
        if (options.direct3D != 0) {
            const auto window = std::make_shared<libretrodroid::Direct3DWindow>();
            window->version = options.direct3D;
            window->checked = true;
            engine.useDirect3D(window);
        }
#endif

        engine.create(
            options.glesVersion, options.core, options.systemDir, options.savesDir, options.variables,
            libretrodroid::ShaderManager::Config { options.shader, {} },
            60.0f, false, false, false, options.skipDuplicates, std::nullopt, "en"
        );
        destroyAtExit = true;

        retro_system_info info = engine.getSystemInfo();
        std::printf("core: %s %s\n", info.library_name ? info.library_name : "?",
                    info.library_version ? info.library_version : "?");

        if (options.game) {
            engine.loadGameFromPath(*options.game);
        } else {
            retro_game_info noGame {};
            engine.loadGame(noGame);
        }

        for (auto [port, type] : options.controllers) engine.setControllerType(port, type);

        uint32_t emulated = 0, pictures = 0;
        double fps = 0.0;
        engine.getFrameCounters(&emulated, &pictures, &fps);
        // The screen runs at the game's rate: one core frame per step, no waiting (as fast as it can).
        engine.setScreenRefreshRate(options.pace() > 0 ? 1000.0f : float(fps));
        std::printf("game: %.4f fps, aspect %.4f\n", fps, engine.getAspectRatio());

        // A member, so the context outlives ~Runner's engine teardown when a check throws.
        if (!engine.drawsWithVulkan() && !engine.drawsWithDirect3D()) context.emplace(options.width, options.height, options.glesVersion);
        engine.onSurfaceCreated();
        engine.onSurfaceChanged(options.width, options.height);
        engine.resume();
        engine.setFrameSpeed(options.speed);
        engine.setImmersiveMode(options.immersive);
        engine.setMaxFps(options.maxFps, options.fastForwardFps > 0 ? options.fastForwardFps : options.maxFps);

        if (options.sramIn) {
            auto bytes = readFile(*options.sramIn);
            if (!bytes) return fail("cannot read " + *options.sramIn);
            if (!engine.unserializeSRAM(bytes->data(), bytes->size())) return fail("the core refused the save memory");
        }

        if (options.refusedState) {
            auto bytes = readFile(*options.refusedState);
            if (!bytes) return fail("cannot read " + *options.refusedState);
            if (engine.unserializeState(bytes->data(), bytes->size())) return fail("the save state wasn't refused");
        }

        if (!options.cheats.empty()) engine.setCheats(options.cheats);

        const unsigned stateFrame = options.frames / 2;
        const unsigned replayFrames = std::min(30u, options.frames - stateFrame);
        std::vector<int8_t> state;
        std::vector<uint64_t> recorded;

        Picture last;
        double dueFrames = 0.0;
        const auto start = std::chrono::steady_clock::now();
        for (unsigned frame = 0; frame < options.frames; frame++) {
            if (options.checkState && frame == stateFrame) {
                state = takeBytes(engine.serializeState());
            }
            if (options.newSurface == frame && context) {
                // A really new context: everything made in the old one is gone.
                context.emplace(options.width, options.height, options.glesVersion);
                engine.onSurfaceCreated();
                engine.onSurfaceChanged(options.width, options.height);
            }
            if (options.loseGraphics == frame) {
                if (context) {
                    engine.remakeGraphics([&] { context.emplace(options.width, options.height, options.glesVersion); });
                } else {
                    libretrodroid::loseGraphicsCard();
                    runFrame(frame);
                    if (!engine.getGraphics()->isBroken()) return fail("the lost graphics card went unnoticed");
                    engine.remakeGraphics();
                }
                engine.onSurfaceChanged(options.width, options.height);
            }
            for (const auto& [changeFrame, shader] : options.newShaders) {
                if (changeFrame == frame) engine.setShaderConfig({ shader, {} });
            }
            if (options.pace() > 0) {
                // Games can change their rate.
                engine.getFrameCounters(&emulated, &pictures, &fps);
                dueFrames += fps * options.speed / options.pace();
            }
            last = runFrame(frame);
            // The game's picture must be there at once: a filter change shows no black frame.
            for (const auto& [changeFrame, shader] : options.newShaders) {
                if (options.expectPicture && changeFrame == frame && last.colours() < 2) {
                    return fail("no picture after the filter change at frame " + std::to_string(frame));
                }
            }
            if (options.checkState && !state.empty() && frame >= stateFrame && frame < stateFrame + replayFrames) {
                recorded.push_back(last.hash());
            }
        }

        engine.getFrameCounters(&emulated, &pictures, &fps);
        std::printf("frames: %u emulated, %u pictures, %zu different pictures\n",
                    emulated, pictures, pictureHashes.size());
        std::printf("audio: %llu frames at %d Hz, %llu non-silent samples, peak %d, rms %.1f\n",
                    (unsigned long long) audio.frames, HeadlessAudioOutput::SAMPLE_RATE,
                    (unsigned long long) audio.nonSilentSamples, audio.peak, audio.rms());

        bool passed = true;

        if (options.expectShape) {
            const auto bounds = engine.getPictureBounds();
            const float shape = std::abs(bounds.right - bounds.left) * float(options.width) / (std::abs(bounds.bottom - bounds.top) * float(options.height));
            if (std::abs(shape - *options.expectShape) > 0.01f) {
                std::printf("the picture is %.3f times as wide as it's tall\n", shape);
                passed = false;
            }
        }
        if (options.pace() > 0) {
            // The game keeps its speed, or fast-forward's, whatever the number of pictures.
            const std::chrono::duration<double> spent = std::chrono::steady_clock::now() - start;
            const double pace = options.frames / spent.count(), speed = emulated / dueFrames;
            const double shown = pictures / spent.count();
            // The limit is exact; a busy computer may show fewer. At 30 or less, fast-forward shows its usual 30, however many steps that takes.
            const bool paced = options.speed == 1 || options.pace() > 30;
            const bool ok = shown < options.pace() * 1.03 + 1.0 && (!paced || (pace > options.pace() * 0.5 && std::abs(speed - 1.0) < 0.06));
            std::printf("check max fps: %s (%.1f new pictures a second of %.1f, %.2f of the speed)\n", ok ? "ok" : "FAILED", shown, pace, speed);
            passed &= ok;
        }
        if (options.minimized) {
            const auto added = memoryAdded / 1024 / 1024;
            const bool ok = added < 32;
            std::printf("check memory: %s (%lld MB more while minimized)\n", ok ? "ok" : "FAILED", (long long) added);
            passed &= ok;
        }
        if (options.expectPicture) {
            size_t colours = last.colours();
            bool ok = pictures > 0 && colours > 1;
            std::printf("check picture: %s (%zu colours on the last picture)\n", ok ? "ok" : "FAILED", colours);
            passed &= ok;
        }
        if (options.expectAudio) {
            bool ok = audio.peak > 0;
            std::printf("check audio: %s\n", ok ? "ok" : "FAILED");
            passed &= ok;
        }
        if (options.expectInput) {
            std::printf("check input: %s (%u of %u presses changed the picture)\n",
                        pressesChangingPicture > 0 ? "ok" : "FAILED", pressesChangingPicture,
                        unsigned(options.presses.size()));
            passed &= pressesChangingPicture > 0;
        }
        if (options.expectFps) {
            bool ok = std::lround(fps) == long(*options.expectFps);
            std::printf("check frame rate: %s (%.2f)\n", ok ? "ok" : "FAILED", fps);
            passed &= ok;
        }
        if (options.expectDisks) {
            int disks = engine.availableDisks();
            bool ok = disks == int(*options.expectDisks);
            std::printf("check disks: %s (%d)\n", ok ? "ok" : "FAILED", disks);
            passed &= ok;
        }
        if (options.checkState) passed &= checkState(state, recorded, stateFrame);
        if (options.checkSram) passed &= checkSram();
        if (options.expectSram) {
            auto sram = takeBytes(engine.serializeSRAM());
            auto [offset, expected] = *options.expectSram;
            bool ok = offset < sram.size() && (uint8_t(sram[offset]) == expected);
            std::printf("check save memory byte %u: %s (%s, expected %02X)\n", offset, ok ? "ok" : "FAILED",
                        offset < sram.size() ? ([&] { static char hex[3]; std::snprintf(hex, 3, "%02X", uint8_t(sram[offset])); return hex; })() : "none",
                        expected);
            passed &= ok;
        }

        if (!options.expectRam.empty()) {
            auto ram = engine.readMemory(RETRO_MEMORY_SYSTEM_RAM);
            for (auto [offset, expected] : options.expectRam) {
                bool ok = offset < ram.size() && ram[offset] == expected;
                if (offset < ram.size()) {
                    std::printf("check RAM byte %X: %s (%02X, expected %02X)\n", offset, ok ? "ok" : "FAILED", ram[offset], expected);
                } else {
                    std::printf("check RAM byte %X: FAILED (RAM is %zu bytes)\n", offset, ram.size());
                }
                passed &= ok;
            }
        }

        if (options.screenshot) {
            bool ok = last.writePpm(*options.screenshot);
            std::printf("screenshot: %s%s\n", options.screenshot->c_str(), ok ? "" : " (FAILED to write)");
            passed &= ok;
        }
        if (options.sramOut) {
            auto sram = takeBytes(engine.serializeSRAM());
            bool ok = writeFile(*options.sramOut, sram.data(), sram.size());
            std::printf("save memory: %zu bytes to %s%s\n", sram.size(), options.sramOut->c_str(), ok ? "" : " (FAILED)");
            passed &= ok;
        }
        if (options.stateOut) {
            auto bytes = takeBytes(engine.serializeState());
            bool ok = !bytes.empty() && writeFile(*options.stateOut, bytes.data(), bytes.size());
            std::printf("state: %zu bytes to %s%s\n", bytes.size(), options.stateOut->c_str(), ok ? "" : " (FAILED)");
            passed &= ok;
        }

#ifndef _WIN32
        GLenum glError = context ? glGetError() : GL_NO_ERROR;
        if (glError != GL_NO_ERROR) {
            std::printf("OpenGL error 0x%x left after the run\n", glError);
        }
#endif

        engine.pause();
        engine.destroy();
        destroyAtExit = false;
        std::printf("result: %s\n", passed ? "PASS" : "FAIL");
        return passed ? 0 : 1;
    }

    ~Runner() {
        if (destroyAtExit) LibretroDroid::getInstance().destroy();
    }

private:
    size_t memoryBefore = 0;
    int64_t memoryAdded = 0;

    Picture runFrame(unsigned frame) {
        auto& engine = LibretroDroid::getInstance();
        applyInput(frame);
        engine.step();
        if (options.minimized && frame >= 10 && frame + 10 < options.frames) {
            engine.getGraphics()->skipPresent();
            // Once everything has been made.
            if (frame == 60) memoryBefore = libretrodroid::usedMemory();
            if (frame + 11 == options.frames) memoryAdded = int64_t(libretrodroid::usedMemory()) - int64_t(memoryBefore);
            return {};
        }
        Picture picture = Picture::read(*engine.getGraphics(), options.width, options.height);
        engine.getGraphics()->present();
        uint64_t hash = picture.hash();
        pictureHashes.insert(hash);

        // Input check: compares the picture a few frames into each press with the one just before it.
        for (const Press& press : options.presses) {
            if (frame + 1 == press.frame) beforePress[&press - options.presses.data()] = hash;
            if (frame == press.frame + std::min(press.duration - 1, 5u)) {
                auto before = beforePress.find(&press - options.presses.data());
                if (before != beforePress.end() && before->second != hash) pressesChangingPicture++;
            }
        }

        uint32_t emulated = 0, pictures = 0;
        double fps = 0.0;
        engine.getFrameCounters(&emulated, &pictures, &fps);
        if (auto* output = HeadlessAudioOutput::current(); output != nullptr && fps > 0) {
            // One video frame of sound, keeping the fraction so long runs stay exact.
            audioDebt += HeadlessAudioOutput::SAMPLE_RATE / fps;
            auto frames = int32_t(audioDebt);
            audioDebt -= frames;
            audio.add(output->pull(frames));
        }
        return picture;
    }

    void applyInput(unsigned frame) {
        auto& engine = LibretroDroid::getInstance();
        for (const Press& press : options.presses) {
            if (press.tap) {
                if (frame != press.frame) continue;
                engine.setTouchPad(1u << press.button, 0, 0, 0, 0);
                engine.setTouchPad(0, 0, 0, 0, 0);
                continue;
            }
            if (frame == press.frame) engine.onButton(press.port, press.button, true);
            if (frame == press.frame + press.duration) engine.onButton(press.port, press.button, false);
        }
    }

    bool checkState(const std::vector<int8_t>& state, const std::vector<uint64_t>& recorded, unsigned stateFrame) {
        auto& engine = LibretroDroid::getInstance();
        if (state.empty()) {
            std::printf("check state: FAILED (the core saved no state)\n");
            return false;
        }
        std::vector<int8_t> copy = state;
        if (!engine.unserializeState(copy.data(), copy.size())) {
            std::printf("check state: FAILED (the core refused its own state)\n");
            return false;
        }
        // Input is released, then replayed from the state's frame exactly as in the first run.
        for (const Press& press : options.presses) engine.onButton(press.port, press.button, false);
        for (const Press& press : options.presses) {
            if (!press.tap && press.frame < stateFrame && stateFrame < press.frame + press.duration) {
                engine.onButton(press.port, press.button, true);
            }
        }
        size_t same = 0;
        for (size_t i = 0; i < recorded.size(); i++) {
            Picture picture = runFrame(stateFrame + unsigned(i));
            if (picture.hash() == recorded[i]) same++;
        }
        // The engine shows a picture one step after the core makes it: the first replayed frame may
        // still show the picture from before loading.
        bool ok = recorded.size() > 1 && same + 1 >= recorded.size();
        std::printf("check state: %s (%zu bytes, %zu of %zu replayed pictures identical)\n",
                    ok ? "ok" : "FAILED", state.size(), same, recorded.size());
        return ok;
    }

    bool checkSram() {
        auto& engine = LibretroDroid::getInstance();
        auto sram = takeBytes(engine.serializeSRAM());
        if (sram.empty()) {
            std::printf("check save memory: ok (the game has none)\n");
            return true;
        }
        std::vector<int8_t> changed(sram.size(), 0x5A);
        engine.unserializeSRAM(changed.data(), changed.size());
        bool replaced = takeBytes(engine.serializeSRAM()) == changed;
        std::vector<int8_t> copy = sram;
        engine.unserializeSRAM(copy.data(), copy.size());
        bool restored = takeBytes(engine.serializeSRAM()) == sram;
        bool used = std::any_of(sram.begin(), sram.end(), [](int8_t byte) { return byte != 0; });
        bool ok = replaced && restored;
        std::printf("check save memory: %s (%zu bytes, %s)\n", ok ? "ok" : "FAILED", sram.size(),
                    used ? "written by the game" : "all zero");
        return ok;
    }

    int fail(const std::string& message) {
        std::printf("error: %s\nresult: FAIL\n", message.c_str());
        return 1;
    }

    const Options& options;
    std::optional<OffscreenContext> context;
    bool destroyAtExit = false;
    std::set<uint64_t> pictureHashes;
    std::map<size_t, uint64_t> beforePress;
    unsigned pressesChangingPicture = 0;
    AudioStats audio;
    double audioDebt = 0.0;
};

} // namespace

int main(int argc, char** argv) {
    Options options = parseOptions(argc, argv);
    try {
        Runner runner(options);
        return runner.run();
    } catch (const std::exception& error) {
        std::printf("error: %s\nresult: FAIL\n", error.what());
        return 1;
    }
}
