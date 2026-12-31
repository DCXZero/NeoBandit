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

#include <array>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <windows.h>

#include <shlobj.h>
#else
#include <execinfo.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

#include "audiooutput.h"
#include "microphone.h"
#include "platform.h"
#include "util/files.h"

namespace {

std::mutex logLock;
std::FILE* logFile = nullptr;

/** The last line of a session with no crash. */
constexpr const char* CLOSED = "Closed";
constexpr int MOST_FRAMES = 40;

#ifdef _WIN32
/** Where in which file: the app, a core, the graphics driver. */
void logPlace(const char* what, const void* address) {
    HMODULE module = nullptr;
    char name[MAX_PATH] = "?";
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCSTR>(address), &module)) {
        GetModuleFileNameA(module, name, sizeof(name));
    }
    std::fprintf(logFile, "%s %s +0x%llX\n", what, name, static_cast<unsigned long long>(static_cast<const char*>(address) - reinterpret_cast<char*>(module)));
    std::fflush(logFile);
}

/** What was running, from the last to the first. No lock in these: the thread that crashed may hold it. */
void logStack(CONTEXT context) {
    for (int i = 0; i < MOST_FRAMES && context.Rip != 0; i++) {
        logPlace("  in", reinterpret_cast<void*>(context.Rip));
        DWORD64 base = 0;
        if (auto* function = RtlLookupFunctionEntry(context.Rip, &base, nullptr)) {
            void* data = nullptr;
            DWORD64 frame = 0;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, context.Rip, function, &context, &data, &frame, nullptr);
        } else {
            // It has nothing on the stack but where it goes back to.
            context.Rip = *reinterpret_cast<DWORD64*>(context.Rsp);
            context.Rsp += 8;
        }
    }
}

LONG WINAPI logCrash(EXCEPTION_POINTERS* info) {
    // It may be called again for the same one.
    static bool told = false;
    if (logFile != nullptr && !std::exchange(told, true)) {
        std::fprintf(logFile, "CRASH 0x%08lX\n", info->ExceptionRecord->ExceptionCode);
        logPlace("  at", info->ExceptionRecord->ExceptionAddress);
        logStack(*info->ContextRecord);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

/** The app or a core gave up: an error that nothing took care of. */
void logAbort(int) {
    if (logFile == nullptr) return;
    std::fprintf(logFile, "CRASH: abort\n");
    CONTEXT context;
    RtlCaptureContext(&context);
    logStack(context);
}

void watchCrashes() {
    SetUnhandledExceptionFilter(logCrash);
    std::signal(SIGABRT, logAbort);
}
#else
void logCrash(int signal) {
    if (logFile != nullptr) {
        // No lock: the thread that crashed may hold it.
        const int file = fileno(logFile);
        dprintf(file, "CRASH: signal %d\n", signal);
        std::array<void*, MOST_FRAMES> frames;
        backtrace_symbols_fd(frames.data(), backtrace(frames.data(), MOST_FRAMES), file);
    }
    // The system's own, now that ours is gone.
    raise(signal);
}

void watchCrashes() {
    struct sigaction action {};
    action.sa_handler = logCrash;
    action.sa_flags = int(SA_RESETHAND) | SA_NODEFER | SA_ONSTACK;
    for (const int signal : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT}) sigaction(signal, &action, nullptr);
    // The first one loads a library, which a crash may not let it do.
    std::array<void*, 1> none;
    backtrace(none.data(), 1);
}
#endif

/** Whether the session of a log ended without a crash. */
bool endedWell(const std::filesystem::path& path) {
    std::ifstream file(path);
    std::string line, last;
    while (std::getline(file, line)) if (!line.empty()) last = line;
    if (!last.empty() && last.back() == '\r') last.pop_back();
    return last.empty() || last == CLOSED;
}

/** The app is open twice: the log isn't a crash's, but the other one's. On Windows it can't be moved then. */
bool inUse([[maybe_unused]] const std::filesystem::path& path) {
#ifdef _WIN32
    return false;
#else
    const int file = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (file < 0) return false;
    const bool taken = flock(file, LOCK_EX | LOCK_NB) != 0;
    close(file);
    return taken;
#endif
}

} // namespace

namespace app {

void openLog(const std::string& path) {
    std::lock_guard<std::mutex> guard(logLock);
    // The log of a crash stays until the next one, however many times the app is opened after it.
    const auto place = lemuroid::files::pathOf(path);
    bool shared = inUse(place);
    if (!shared && !endedWell(place)) {
        std::error_code problem;
        std::filesystem::rename(place, place.parent_path() / "log-crash.txt", problem);
        shared = bool(problem);
    }
    // With the app open twice, both write in it.
#ifdef _WIN32
    logFile = _wfopen(place.c_str(), shared ? L"a" : L"w");
#else
    logFile = std::fopen(path.c_str(), shared ? "ae" : "we");
    // Until the app ends, however it does; not in the programs it opens ("e").
    if (logFile != nullptr) flock(fileno(logFile), LOCK_EX | LOCK_NB);
#endif
    watchCrashes();
}

void closeLog() { logLine(CLOSED); }

bool hasFileManager() { return qEnvironmentVariable("XDG_CURRENT_DESKTOP") != "gamescope"; }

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
