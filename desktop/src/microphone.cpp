// SPDX-License-Identifier: GPL-3.0-or-later
// Lemuroid-S.
#include "microphone.h"

#include <SDL3/SDL.h>

#include <mutex>

#include "platform_sdl.h"

namespace app {

namespace {

std::mutex choiceLock;
std::string choice;

std::string chosen() {
    std::lock_guard<std::mutex> guard(choiceLock);
    return choice;
}

SDL_AudioDeviceID deviceCalled(const std::string& name) {
    SDL_AudioDeviceID found = SDL_AUDIO_DEVICE_DEFAULT_RECORDING;
    int count = 0;
    auto* devices = SDL_GetAudioRecordingDevices(&count);
    for (int i = 0; i < count; i++) {
        const char* itsName = SDL_GetAudioDeviceName(devices[i]);
        if (!name.empty() && itsName != nullptr && name == itsName) found = devices[i];
    }
    SDL_free(devices);
    return found;
}

/** Only for the game's thread. */
class Microphone {
public:
    explicit Microphone(int rate) : rate(rate) {}
    ~Microphone() { close(); }
    Microphone(const Microphone&) = delete;
    Microphone& operator=(const Microphone&) = delete;

    bool listen(bool on) {
        if (!on) {
            if (stream != nullptr) SDL_PauseAudioStreamDevice(stream);
            listening = false;
            return true;
        }
        const auto wanted = chosen();
        if (stream != nullptr && wanted != opened) close();
        if (wanted == NO_MICROPHONE) return false;
        if (stream == nullptr && !open(wanted)) return false;
        // Nothing from the last time.
        SDL_ClearAudioStream(stream);
        listening = SDL_ResumeAudioStreamDevice(stream);
        return listening;
    }

    bool isListening() const { return listening; }
    int sampleRate() const { return rate; }

    int read(int16_t* samples, size_t count) {
        if (!listening) return -1;
        const int bytes = SDL_GetAudioStreamData(stream, samples, int(count * sizeof(int16_t)));
        return bytes < 0 ? -1 : bytes / int(sizeof(int16_t));
    }

private:
    bool open(const std::string& name) {
        const SDL_AudioSpec spec {SDL_AUDIO_S16, 1, rate};
        stream = SDL_OpenAudioDeviceStream(deviceCalled(name), &spec, &Microphone::recorded, this);
        if (stream == nullptr) {
            logLine(std::string("No microphone: ") + SDL_GetError());
            return false;
        }
        opened = name;
        const char* used = SDL_GetAudioDeviceName(SDL_GetAudioStreamDevice(stream));
        logLine(std::string("Microphone: ") + (used != nullptr ? used : "the system's") + ", " + std::to_string(rate) + " Hz");
        return true;
    }

    void close() {
        // Waits for a running callback.
        if (stream != nullptr) SDL_DestroyAudioStream(stream);
        stream = nullptr;
        listening = false;
    }

    /** With the stream locked. A paused game reads nothing: what it would hear late is thrown away. */
    static void SDLCALL recorded(void* self, SDL_AudioStream* stream, int, int) {
        const int quarterSecond = static_cast<Microphone*>(self)->rate / 4 * int(sizeof(int16_t));
        if (SDL_GetAudioStreamAvailable(stream) > quarterSecond) SDL_ClearAudioStream(stream);
    }

    const int rate;
    SDL_AudioStream* stream = nullptr;
    std::string opened;
    bool listening = false;
};

Microphone* from(retro_microphone_t* microphone) { return reinterpret_cast<Microphone*>(microphone); }
const Microphone* from(const retro_microphone_t* microphone) { return reinterpret_cast<const Microphone*>(microphone); }

} // namespace

std::vector<std::string> microphones() {
    std::vector<std::string> names;
    int count = 0;
    auto* devices = SDL_GetAudioRecordingDevices(&count);
    for (int i = 0; i < count; i++) if (const char* name = SDL_GetAudioDeviceName(devices[i])) names.emplace_back(name);
    SDL_free(devices);
    return names;
}

void chooseMicrophone(const std::string& name) {
    std::lock_guard<std::mutex> guard(choiceLock);
    choice = name;
}

void fillMicrophoneInterface(retro_microphone_interface& microphone) {
    microphone.interface_version = RETRO_MICROPHONE_INTERFACE_VERSION;
    microphone.open_mic = [](const retro_microphone_params_t* params) {
        // No rate: the core takes any.
        return reinterpret_cast<retro_microphone_t*>(new Microphone(params != nullptr && params->rate > 0 ? int(params->rate) : 44100));
    };
    microphone.close_mic = [](retro_microphone_t* closed) { delete from(closed); };
    microphone.get_params = [](const retro_microphone_t* asked, retro_microphone_params_t* params) {
        if (asked == nullptr || params == nullptr) return false;
        params->rate = unsigned(from(asked)->sampleRate());
        return true;
    };
    microphone.set_mic_state = [](retro_microphone_t* changed, bool on) { return changed != nullptr && from(changed)->listen(on); };
    microphone.get_mic_state = [](const retro_microphone_t* asked) { return asked != nullptr && from(asked)->isListening(); };
    microphone.read_mic = [](retro_microphone_t* heard, int16_t* samples, size_t count) {
        return heard == nullptr || samples == nullptr ? -1 : from(heard)->read(samples, count);
    };
}

} // namespace app
