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

#ifndef LIBRETRODROID_OBOEAUDIOOUTPUT_H
#define LIBRETRODROID_OBOEAUDIOOUTPUT_H

#include <memory>
#include <mutex>
#include <oboe/Oboe.h>

#include "../core/audiooutput.h"

namespace libretrodroid {

/** Android's sound output, through Oboe (AAudio, or OpenSL ES on older devices). */
class OboeAudioOutput: public AudioOutput, public oboe::AudioStreamCallback {
public:
    OboeAudioOutput() = default;
    ~OboeAudioOutput() override;

    bool lowLatencyRecommended() const override;
    int32_t open(AudioSource* source, bool lowLatency, int32_t framesPerCallback) override;
    void start() override;
    void stop() override;

    oboe::DataCallbackResult onAudioReady(oboe::AudioStream* oboeStream, void* audioData, int32_t numFrames) override;
    void onErrorAfterClose(oboe::AudioStream* oldStream, oboe::Result result) override;

private:
    int32_t openStream();

    // Guards [stream], which a device change (e.g. Bluetooth) replaces from Oboe's own thread.
    std::mutex streamLock;

    AudioSource* source = nullptr;
    bool lowLatency = false;
    int32_t framesPerCallback = 0;

    oboe::ManagedStream stream = nullptr;
    std::unique_ptr<oboe::LatencyTuner> latencyTuner = nullptr;
};

} // namespace libretrodroid

#endif //LIBRETRODROID_OBOEAUDIOOUTPUT_H
