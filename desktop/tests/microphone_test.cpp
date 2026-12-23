// SPDX-License-Identifier: GPL-3.0-or-later
// NeoBandit.
#include "doctest.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

#include "microphone.h"

TEST_CASE("microphone: a game hears it only while it listens") {
    // SDL's own pretend microphone, which plays a file: always the same loud sample.
    const auto file = std::filesystem::temp_directory_path() / "neobandit-microphone-test";
    {
        const std::vector<int16_t> sound(4'000'000, 12000);
        std::ofstream(file, std::ios::binary).write(reinterpret_cast<const char*>(sound.data()), std::streamsize(sound.size() * 2));
    }
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "disk", SDL_HINT_OVERRIDE);
    SDL_SetHint(SDL_HINT_AUDIO_DISK_INPUT_FILE, file.string().c_str());
    REQUIRE(SDL_InitSubSystem(SDL_INIT_AUDIO));
    CHECK(app::microphones().size() == 1);
    app::chooseMicrophone("one that was unplugged");

    retro_microphone_interface interface {};
    app::fillMicrophoneInterface(interface);
    const retro_microphone_params_t wanted {47743};
    auto* microphone = interface.open_mic(&wanted);
    REQUIRE(microphone != nullptr);
    retro_microphone_params_t params {};
    CHECK(interface.get_params(microphone, &params));
    CHECK(params.rate == 47743);

    std::vector<int16_t> samples(735);
    CHECK_FALSE(interface.get_mic_state(microphone));
    CHECK(interface.read_mic(microphone, samples.data(), samples.size()) == -1);

    REQUIRE(interface.set_mic_state(microphone, true));
    CHECK(interface.get_mic_state(microphone));
    int heard = 0;
    for (int i = 0; i < 100 && heard < 4000; i++) {
        SDL_Delay(16);
        const int read = interface.read_mic(microphone, samples.data(), samples.size());
        REQUIRE(read >= 0);
        REQUIRE(read <= int(samples.size()));
        heard += int(std::count_if(samples.begin(), samples.begin() + read, [](int16_t s) { return s > 11000 && s < 13000; }));
    }
    CHECK(heard >= 4000);

    // A paused game reads nothing: it doesn't pile up.
    SDL_Delay(700);
    samples.resize(47743);
    CHECK(interface.read_mic(microphone, samples.data(), samples.size()) <= 47743 / 4 + 4096);

    CHECK(interface.set_mic_state(microphone, false));
    CHECK(interface.read_mic(microphone, samples.data(), samples.size()) == -1);
    app::chooseMicrophone(app::NO_MICROPHONE);
    CHECK_FALSE(interface.set_mic_state(microphone, true));
    CHECK_FALSE(interface.get_mic_state(microphone));
    interface.close_mic(microphone);
    app::chooseMicrophone(app::DEFAULT_MICROPHONE);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    std::filesystem::remove(file);
}
