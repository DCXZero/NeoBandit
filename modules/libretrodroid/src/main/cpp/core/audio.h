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

#ifndef LIBRETRODROID_AUDIO_H
#define LIBRETRODROID_AUDIO_H

#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

#include "audiobuffer.h"
#include "audiooutput.h"
#include "resamplers/linearresampler.h"
#include "timestretch.h"

namespace libretrodroid {

/**
 * The game's sound: buffered, resampled to the output's rate and kept in step with it (see
 * computeDynamicBufferConversionFactor). NeoBandit: portable; the sound card itself is the
 * platform's AudioOutput (Oboe on Android).
 */
class Audio: public AudioSource {
private:
    struct AudioLatencySettings {
        unsigned bufferSizeInVideoFrames;
        bool useLowLatencyStream;
    };

    const AudioLatencySettings DEFAULT_LATENCY_SETTINGS { 8, false };
    const AudioLatencySettings LOW_LATENCY_SETTINGS { 4, true };

public:
    Audio(int32_t sampleRate, double refreshRate, bool preferLowLatencyAudio);
    ~Audio() override;

    void start();
    void stop();

    void render(int16_t* output, int32_t frames) override;
    void onOutputReopened(int32_t sampleRate) override;

public:
    void write(const int16_t *data, size_t frames);
    /** NeoBandit: how many times faster the game runs. Its sound keeps its pitch: parts of it are left out. */
    void setPlaybackSpeed(const double newPlaybackSpeed);
    void setVolume(float newVolume);

private:
    static int32_t roundToEven(int32_t x);
    double computeDynamicBufferConversionFactor(double dt);
    int32_t computeAudioBufferSize();
    void configureBuffers(int32_t outputSampleRate);
    AudioLatencySettings findBestLatencySettings(bool preferLowLatencyAudio) const;
    double computeMaximumLatency() const;

private:
    const double kp = 0.006;
    const double ki = 0.00002;
    const double maxp = 0.003;
    const double maxi = 0.02;

    LinearResampler resampler;
    std::unique_ptr<AudioBuffer> fifoBuffer = nullptr;
    std::unique_ptr<int16_t[]> temporaryAudioBuffer = nullptr;
    // Stereo frames temporaryAudioBuffer holds (the most read from the FIFO in one callback).
    int32_t temporaryAudioBufferFrames = 0;
    // NeoBandit: a reopened output (e.g. Bluetooth) replaces the buffers while the emulation thread
    // writes to them (first one) and the audio thread reads them (second one). Two, so that those
    // never meet: the audio thread doesn't wait, it would be silent.
    std::mutex writerMutex, buffersMutex;

    std::unique_ptr<AudioOutput> output;

    std::atomic<bool> startRequested { false };
    int32_t inputSampleRate;
    double contentRefreshRate = 60.0;

    double baseConversionFactor = 1.0;

    double framesToSubmit = 0.0;
    double errorIntegral = 0.0;

    /** Of the emulation thread, like what it gives. */
    TimeStretch timeStretch;
    std::vector<int16_t> stretched;
    /** The speed it's for, and the one the game really runs at. */
    double stretchedFor = 1.0;
    double stretchSpeed = 1.0;

    std::atomic<double> playbackSpeed { 1.0 };
    std::atomic<float> volume { 1.0f };

    AudioLatencySettings audioLatencySettings = DEFAULT_LATENCY_SETTINGS;
};

} // namespace libretrodroid

#endif //LIBRETRODROID_AUDIO_H
