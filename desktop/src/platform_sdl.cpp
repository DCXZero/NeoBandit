// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.

// platform.h (what the engine needs from the system) with SDL: sound, log, OpenGL functions.
#include "platform_sdl.h"

#include <SDL3/SDL.h>

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QOpenGLContext>
#include <QProcess>
#include <QUrl>

#include <cstdio>
#include <filesystem>
#include <memory>
#include <mutex>
#include <vector>

#ifdef _WIN32
#include <windows.h>

#include <shlobj.h>
#endif

#include "audiooutput.h"
#include "microphone.h"
#include "platform.h"
#include "util/files.h"

namespace {

std::mutex logLock;
std::FILE* logFile = nullptr;

#ifdef _WIN32
/** A crash: which file (the app, a core, the graphics driver) and where in it. */
LONG WINAPI logCrash(EXCEPTION_POINTERS* info) {
    const auto* record = info->ExceptionRecord;
    HMODULE module = nullptr;
    char name[MAX_PATH] = "?";
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           static_cast<LPCSTR>(record->ExceptionAddress), &module)) {
        GetModuleFileNameA(module, name, sizeof(name));
    }
    // No lock: the thread that crashed may hold it.
    if (logFile != nullptr) {
        std::fprintf(logFile, "CRASH 0x%08lX in %s at +0x%llX\n", record->ExceptionCode, name,
                     static_cast<unsigned long long>(static_cast<char*>(record->ExceptionAddress) - reinterpret_cast<char*>(module)));
        std::fflush(logFile);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
#endif

} // namespace

namespace app {

void openLog(const std::string& path) {
    std::lock_guard<std::mutex> guard(logLock);
#ifdef _WIN32
    logFile = _wfopen(lemuroid::files::pathOf(path).c_str(), L"w");
    SetUnhandledExceptionFilter(logCrash);
#else
    logFile = std::fopen(path.c_str(), "w");
#endif
}

void showInFolder(const QString& path) {
    const auto openFolder = [path] { QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath())); };
#ifdef _WIN32
    PIDLIST_ABSOLUTE item = nullptr;
    const auto name = QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath()).toStdWString();
    const bool shown = SUCCEEDED(SHParseDisplayName(name.c_str(), nullptr, &item, 0, nullptr)) && SUCCEEDED(SHOpenFolderAndSelectItems(item, 0, nullptr, 0));
    CoTaskMemFree(item);
    if (!shown) openFolder();
#else
    // What the desktops' file managers have for this. A comma would start another file.
    const auto url = QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath()).toEncoded().replace(",", "%2C");
    auto* tool = new QProcess;
    QObject::connect(tool, &QProcess::finished, tool, [tool, openFolder](int code) {
        if (code != 0) openFolder();
        tool->deleteLater();
    });
    QObject::connect(tool, &QProcess::errorOccurred, tool, [tool, openFolder](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        openFolder();
        tool->deleteLater();
    });
    tool->start("dbus-send", {"--session", "--print-reply", "--dest=org.freedesktop.FileManager1", "/org/freedesktop/FileManager1",
                              "org.freedesktop.FileManager1.ShowItems", "array:string:" + QString::fromLatin1(url), "string:"});
#endif
}

void keepScreenOn(bool on, unsigned long long window) {
#ifdef _WIN32
    (void)window;
    SetThreadExecutionState(on ? ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED : ES_CONTINUOUS);
#else
    // As RetroArch: the desktops' common tool, which also stops by itself when the window is gone.
    static bool was = false;
    if (on == was) return;
    was = on;
    QProcess tool;
    tool.setProgram("xdg-screensaver");
    tool.setArguments({on ? "suspend" : "resume", QString::number(window)});
    tool.setStandardOutputFile(QProcess::nullDevice());
    tool.setStandardErrorFile(QProcess::nullDevice());
    tool.startDetached();
#endif
}

void logLine(const std::string& text) {
    std::lock_guard<std::mutex> guard(logLock);
    for (auto* output : {logFile, stderr}) {
        if (output == nullptr) continue;
        std::fprintf(output, "%s\n", text.c_str());
        // A crash loses nothing.
        std::fflush(output);
    }
}

} // namespace app

namespace libretrodroid {

namespace {

/** The computer's default sound output; SDL converts and follows it when it changes (headphones). */
class SdlAudioOutput : public AudioOutput {
public:
    ~SdlAudioOutput() override {
        // Waits for a running callback.
        if (stream != nullptr) SDL_DestroyAudioStream(stream);
    }

    bool lowLatencyRecommended() const override { return false; }

    // As RetroArch on computers.
    double bufferMilliseconds() const override { return 64; }

    int32_t open(AudioSource* audioSource, bool, int32_t) override {
        source = audioSource;
        SDL_AudioSpec spec { SDL_AUDIO_S16, 2, 48000 };
        SDL_AudioSpec device {};
        // Its own rate: one conversion less.
        if (SDL_GetAudioDeviceFormat(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &device, nullptr) &&
            device.freq >= 32000 && device.freq <= 192000) {
            spec.freq = device.freq;
        }
        stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &SdlAudioOutput::fill, this);
        if (stream == nullptr) {
            app::logLine(std::string("No sound: ") + SDL_GetError());
            return 0;
        }
        app::logLine("Sound: " + std::to_string(spec.freq) + " Hz, " + SDL_GetCurrentAudioDriver());
        return spec.freq;
    }

    void start() override {
        if (stream != nullptr) SDL_ResumeAudioStreamDevice(stream);
    }

    void stop() override {
        if (stream == nullptr) return;
        SDL_PauseAudioStreamDevice(stream);
        SDL_ClearAudioStream(stream);
    }

private:
    static void SDLCALL fill(void* self, SDL_AudioStream* stream, int needed, int) {
        auto& output = *static_cast<SdlAudioOutput*>(self);
        constexpr int FRAME = 2 * sizeof(int16_t);
        const int frames = (needed + FRAME - 1) / FRAME;
        if (frames <= 0) return;
        output.buffer.assign(size_t(frames) * 2, 0);
        output.source->render(output.buffer.data(), frames);
        SDL_PutAudioStreamData(stream, output.buffer.data(), frames * FRAME);
    }

    AudioSource* source = nullptr;
    SDL_AudioStream* stream = nullptr;
    std::vector<int16_t> buffer;
};

} // namespace

namespace platform {

void log(LogLevel level, const char* tag, const char* format, va_list args) {
    // Debug lines come every frame.
    if (level == LogLevel::Debug) return;
    static const char* const names[] = { "D", "I", "W", "E" };
    char text[2048];
    std::vsnprintf(text, sizeof(text), format, args);
    std::string line = std::string(names[int(level)]) + "/" + tag + ": " + text;
    while (line.ends_with('\n')) line.pop_back();
    app::logLine(line);
}

retro_proc_address_t glProcAddress(const char* symbol) { return QOpenGLContext::currentContext()->getProcAddress(symbol); }

void* vulkanLoader() {
#ifdef _WIN32
    static auto* const library = SDL_LoadObject("vulkan-1.dll");
#else
    static auto* const library = SDL_LoadObject("libvulkan.so.1");
#endif
    return library != nullptr ? reinterpret_cast<void*>(SDL_LoadFunction(library, "vkGetInstanceProcAddr")) : nullptr;
}

std::unique_ptr<AudioOutput> createAudioOutput() { return std::make_unique<SdlAudioOutput>(); }

// Desktop cores open files themselves.
bool vfsInterface(retro_vfs_interface_info*) { return false; }

bool microphoneInterface(retro_microphone_interface* microphone) {
    app::fillMicrophoneInterface(*microphone);
    return true;
}

} // namespace platform

} // namespace libretrodroid
