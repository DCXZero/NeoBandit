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

#ifndef LIBRETRODROID_HEADLESSAUDIO_H
#define LIBRETRODROID_HEADLESSAUDIO_H

#include <cstdint>
#include <vector>

#include "audiooutput.h"

namespace libretrodroid {

/**
 * Lemuroid-S: an audio output with no sound card. Nothing plays by itself: the caller pulls the
 * engine's output with pull(), at its own pace (the headless runner pulls one video frame's worth
 * after each frame), so a run is the same however fast the machine is.
 */
class HeadlessAudioOutput : public AudioOutput {
public:
    static constexpr int32_t SAMPLE_RATE = 48000;

    ~HeadlessAudioOutput() override;

    /** The output the engine opened last, or null. */
    static HeadlessAudioOutput* current();

    bool lowLatencyRecommended() const override { return false; }
    int32_t open(AudioSource* source, bool lowLatency, int32_t framesPerCallback) override;
    void start() override { started = true; }
    void stop() override { started = false; }

    /** Renders [frames] stereo frames from the engine; silence while stopped. */
    const std::vector<int16_t>& pull(int32_t frames);

private:
    AudioSource* source = nullptr;
    bool started = false;
    std::vector<int16_t> buffer;
};

} // namespace libretrodroid

#endif //LIBRETRODROID_HEADLESSAUDIO_H
