// NeoBandit test core: a tiny libretro core that does what is allowed but unusual, to check that the
// engine copes: a picture that ends at the last byte of its memory, sound sent one sample at a time, a
// Vulkan request, options without values, a disk interface from the stack, a new frame rate during the
// game. What it finds goes in its system RAM (see run-tests.sh); a call that must not happen aborts.
//
// A game whose file name contains "refuse" isn't loaded. One containing "hardware" is drawn with OpenGL
// ES 3 into the framebuffer asked for once, at the start, as mupen64plus does; with "bigger" too,
// at twice the size it announced, as vecx does. If the app prefers Vulkan or Direct3D 11 it's drawn with it (see
// testcorehardware.h for "negotiate1", "negotiate2", "commands" and "semaphores"), unless the name
// contains "opengl". One containing "still"
// draws its picture once and then repeats it (no new data), as many cores do. One containing "wide" becomes
// four times as wide as it's tall during the game. TEST_CORE_NAME changes the
// core's name; a state of the wrong size aborts. Compiled against libretro.h only.

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#include <unistd.h>
#endif

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "libretro.h"
#include "testcorehardware.h"

namespace {

constexpr unsigned WIDTH = 160, HEIGHT = 120, PITCH_PIXELS = 256;

retro_environment_t environment;
retro_video_refresh_t videoRefresh;
retro_audio_sample_t audioSample;
retro_input_poll_t inputPoll;
uint8_t ram[16];
bool loaded = false;
unsigned frame = 0;
uint8_t* memory = nullptr;
size_t memorySize = 0;
uint16_t* picture = nullptr;
bool hardware = false;
bool vulkan = false;
bool direct3D = false;
bool bigger = false;
bool still = false;
bool wide = false;
retro_hw_render_callback hw {};
unsigned hwFramebuffer = 0;
void (*bindFramebuffer)(unsigned, unsigned) = nullptr;
void (*clearColor)(float, float, float, float) = nullptr;
void (*clearBuffers)(unsigned) = nullptr;
void (*enableGl)(unsigned) = nullptr;
void (*disableGl)(unsigned) = nullptr;
void (*scissor)(int, int, int, int) = nullptr;

void fail(const char* what) {
    std::fprintf(stderr, "test core: %s\n", what);
    std::abort();
}

unsigned numImages() { return 3; }
unsigned imageIndex() { return 0; }

template <typename T>
void glFunction(T& function, const char* name) {
    function = reinterpret_cast<T>(hw.get_proc_address(name));
    if (function == nullptr) fail(name);
}

void contextReset() {
    if (vulkan) return vulkanReset(environment, WIDTH * (bigger ? 2 : 1), HEIGHT * (bigger ? 2 : 1));
#ifdef _WIN32
    if (direct3D) return direct3DReset(environment, WIDTH * (bigger ? 2 : 1), HEIGHT * (bigger ? 2 : 1));
#endif
    glFunction(bindFramebuffer, "glBindFramebuffer");
    glFunction(clearColor, "glClearColor");
    glFunction(clearBuffers, "glClear");
    glFunction(enableGl, "glEnable");
    glFunction(disableGl, "glDisable");
    glFunction(scissor, "glScissor");
    // Only once, also after a lost graphics context.
    if (hwFramebuffer == 0) hwFramebuffer = unsigned(hw.get_current_framebuffer());
}
void contextDestroy() {
    if (vulkan) vulkanDestroy();
#ifdef _WIN32
    if (direct3D) direct3DDestroy();
#endif
}

/** Two colours that change every frame. */
void drawHardware() {
    constexpr unsigned FRAMEBUFFER = 0x8D40, COLOR_BIT = 0x4000, SCISSOR_TEST = 0x0C11;
    if (vulkan || direct3D) {
        const float light = float(frame % 50 + 50) / 100.0f;
        // The same as below, from the top.
        const int top = bigger ? 30 : HEIGHT - 80;
#ifdef _WIN32
        const auto draw = direct3D ? direct3DDraw : vulkanDraw;
#else
        const auto draw = vulkanDraw;
#endif
        draw({light, 0.2f, 0.1f, 1.0f}, {0.1f, 0.9f, light, 1.0f}, bigger ? 170 : 20, top, bigger ? 100 : 60, bigger ? 80 : 60);
        videoRefresh(RETRO_HW_FRAME_BUFFER_VALID, WIDTH * (bigger ? 2 : 1), HEIGHT * (bigger ? 2 : 1), 0);
        return;
    }
    bindFramebuffer(FRAMEBUFFER, hwFramebuffer);
    clearColor(float(frame % 50 + 50) / 100.0f, 0.2f, 0.1f, 1.0f);
    clearBuffers(COLOR_BIT);
    enableGl(SCISSOR_TEST);
    if (bigger) scissor(170, 130, 100, 80);
    else scissor(20, 20, 60, 60);
    clearColor(0.1f, 0.9f, float(frame % 50 + 50) / 100.0f, 1.0f);
    clearBuffers(COLOR_BIT);
    disableGl(SCISSOR_TEST);
    videoRefresh(RETRO_HW_FRAME_BUFFER_VALID, WIDTH * (bigger ? 2 : 1), HEIGHT * (bigger ? 2 : 1), 0);
}

} // namespace

extern "C" {

void retro_set_environment(retro_environment_t callback) { environment = callback; }
void retro_set_video_refresh(retro_video_refresh_t callback) { videoRefresh = callback; }
void retro_set_audio_sample(retro_audio_sample_t callback) { audioSample = callback; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t) {}
void retro_set_input_poll(retro_input_poll_t callback) { inputPoll = callback; }
void retro_set_input_state(retro_input_state_t) {}
void retro_set_controller_port_device(unsigned, unsigned) {}
unsigned retro_api_version() { return RETRO_API_VERSION; }

void retro_init() {
    // The picture's last pixel is the last byte before a page that can't be read.
#ifdef _WIN32
    constexpr size_t page = 4096;
#else
    const size_t page = size_t(sysconf(_SC_PAGESIZE));
#endif
    const size_t used = ((HEIGHT - 1) * PITCH_PIXELS + WIDTH) * 2;
    const size_t pages = (used + page - 1) / page * page;
    memorySize = pages + page;
#ifdef _WIN32
    DWORD before = 0;
    memory = static_cast<uint8_t*>(VirtualAlloc(nullptr, memorySize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (memory == nullptr || !VirtualProtect(memory + pages, page, PAGE_NOACCESS, &before)) fail("no memory");
#else
    memory = static_cast<uint8_t*>(mmap(nullptr, memorySize, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0));
    if (memory == MAP_FAILED || mprotect(memory + pages, page, PROT_NONE) != 0) fail("no memory");
#endif
    picture = reinterpret_cast<uint16_t*>(memory + pages - used);

    const retro_variable variables[] = {
        { "test_normal", "Normal option; first|second" },
        { "test_no_values", "Description only" },
        { "test_null", nullptr },
        { nullptr, nullptr },
    };
    environment(RETRO_ENVIRONMENT_SET_VARIABLES, const_cast<retro_variable*>(variables));
    retro_variable asked { "test_normal", nullptr };
    ram[0] = environment(RETRO_ENVIRONMENT_GET_VARIABLE, &asked) && asked.value && !std::strcmp(asked.value, "first");
    asked = { "test_no_values", nullptr };
    ram[1] = environment(RETRO_ENVIRONMENT_GET_VARIABLE, &asked) && asked.value && !*asked.value;

    // Gone when this function returns: the engine must keep its own copy.
    retro_disk_control_callback disks {};
    disks.get_num_images = numImages;
    disks.get_image_index = imageIndex;
    environment(RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE, &disks);
    std::memset(&disks, 0xFF, sizeof(disks));
}

void retro_deinit() {
    if (loaded) fail("unloaded without retro_unload_game");
#ifdef _WIN32
    if (memory != nullptr) VirtualFree(memory, 0, MEM_RELEASE);
#else
    if (memory != nullptr) munmap(memory, memorySize);
#endif
    memory = nullptr;
}

void retro_get_system_info(retro_system_info* info) {
    *info = {};
    const char* name = std::getenv("TEST_CORE_NAME");
    info->library_name = name != nullptr ? name : "NeoBandit test core";
    info->library_version = "1";
    info->valid_extensions = "bin";
}

void retro_get_system_av_info(retro_system_av_info* info) {
    info->geometry = { WIDTH, HEIGHT, WIDTH, HEIGHT, 0.0f };
    info->timing = { 60.0, 44100.0 };
}

bool retro_load_game(const retro_game_info* game) {
    if (game != nullptr && game->path != nullptr && std::strstr(game->path, "refuse")) return false;
    unsigned preferred = RETRO_HW_CONTEXT_OPENGLES3;
    environment(RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER, &preferred);
    // Without it, asking is refused.
    retro_hw_render_callback other {};
    other.context_type = RETRO_HW_CONTEXT_VULKAN;
    ram[2] = preferred == RETRO_HW_CONTEXT_VULKAN || !environment(RETRO_ENVIRONMENT_SET_HW_RENDER, &other);
    hardware = game != nullptr && game->path != nullptr && std::strstr(game->path, "hardware");
    still = game != nullptr && game->path != nullptr && std::strstr(game->path, "still");
    wide = game != nullptr && game->path != nullptr && std::strstr(game->path, "wide");
    bigger = hardware && std::strstr(game->path, "bigger") != nullptr;
    if (hardware) {
        const auto wants = [game](const char* what) { return std::strstr(game->path, what) != nullptr; };
        // A core that only has OpenGL.
        if (wants("opengl") && (preferred == RETRO_HW_CONTEXT_VULKAN || preferred == RETRO_HW_CONTEXT_D3D11)) preferred = RETRO_HW_CONTEXT_OPENGL;
        vulkan = preferred == RETRO_HW_CONTEXT_VULKAN;
        direct3D = preferred == RETRO_HW_CONTEXT_D3D11;
        hw.context_type = retro_hw_context_type(preferred);
        hw.context_reset = contextReset;
        hw.context_destroy = contextDestroy;
        hw.bottom_left_origin = true;
        hw.depth = hw.stencil = true;
        if (!environment(RETRO_ENVIRONMENT_SET_HW_RENDER, &hw)) return false;
        if (vulkan) vulkanNegotiate(environment, {wants("negotiate1") ? 1u : wants("negotiate2") ? 2u : 0u, wants("commands"), wants("semaphores")});
    }
    loaded = true;
    return true;
}

void retro_unload_game() {
    if (!loaded) fail("retro_unload_game without a game");
    loaded = false;
}

void retro_run() {
    inputPoll();
    frame++;
    if (frame == 60) {
        retro_system_av_info info {};
        retro_get_system_av_info(&info);
        info.timing = { 50.0, 32000.0 };
        environment(RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO, &info);
    }
    if (hardware && !vulkan && !direct3D && !bigger && frame == 80) {
        // A new picture size during the game.
        retro_game_geometry geometry { WIDTH * 2, HEIGHT * 2, WIDTH * 2, HEIGHT * 2, 0.0f };
        environment(RETRO_ENVIRONMENT_SET_GEOMETRY, &geometry);
    }
    if (wide && frame == 80) {
        // A new shape during the game, as when the DS's screens layout is changed.
        retro_game_geometry geometry { WIDTH, HEIGHT, WIDTH, HEIGHT, 4.0f };
        environment(RETRO_ENVIRONMENT_SET_GEOMETRY, &geometry);
    }
    if (hardware) drawHardware();
    for (unsigned y = 0; y < HEIGHT && !hardware; y++) {
        for (unsigned x = 0; x < WIDTH; x++) {
            picture[y * PITCH_PIXELS + x] = uint16_t(((x + frame) & 31) << 10 | (y & 31) << 5 | 8);
        }
    }
    if (!hardware) videoRefresh(still && frame > 1 ? nullptr : picture, WIDTH, HEIGHT, PITCH_PIXELS * 2);
    const int samples = frame < 60 ? 44100 / 60 : 32000 / 50;
    for (int i = 0; i < samples; i++) {
        const auto value = int16_t(8000 * std::sin(i * 0.06));
        audioSample(value, value);
    }
}

void retro_reset() {}
size_t retro_serialize_size() { return sizeof(frame); }
bool retro_serialize(void* data, size_t) {
    std::memcpy(data, &frame, sizeof(frame));
    // 4 bytes too many, as vecx does where long is 32 bits: caught when the runner has sanitizers.
    std::memset(static_cast<char*>(data) + sizeof(frame), 0x55, 4);
    return true;
}
bool retro_unserialize(const void* data, size_t size) {
    if (size != sizeof(frame)) fail("a state of the wrong size");
    std::memcpy(&frame, data, sizeof(frame));
    return true;
}
void retro_cheat_reset() {}
void retro_cheat_set(unsigned, bool, const char*) {}
size_t retro_get_memory_size(unsigned id) { return id == RETRO_MEMORY_SYSTEM_RAM ? sizeof(ram) : 0; }
void* retro_get_memory_data(unsigned id) { return id == RETRO_MEMORY_SYSTEM_RAM ? ram : nullptr; }

} // extern "C"
