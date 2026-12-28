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

#include "log.h"

#include "audio.h"
#include "platform.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace libretrodroid {

Audio::Audio(int32_t sampleRate, double refreshRate, bool preferLowLatencyAudio) : timeStretch(sampleRate) {
    LOGI("Audio initialization has been called with input sample rate %d", sampleRate);

    contentRefreshRate = refreshRate;
    inputSampleRate = sampleRate;
    output = platform::createAudioOutput();
    audioLatencySettings = findBestLatencySettings(preferLowLatencyAudio);

    LOGI("Using low latency stream: %d", audioLatencySettings.useLowLatencyStream);
    int32_t framesPerCallback = audioLatencySettings.useLowLatencyStream ? 0 : computeAudioBufferSize() / 10;
    int32_t outputSampleRate = output->open(this, audioLatencySettings.useLowLatencyStream, framesPerCallback);
    configureBuffers(outputSampleRate);
}

Audio::~Audio() {
    // Closes the output first: it may still be calling render().
    output = nullptr;
}

void Audio::configureBuffers(int32_t outputSampleRate) {
    std::scoped_lock lock(writerMutex, buffersMutex);
    if (outputSampleRate > 0) {
        int32_t audioBufferSize = computeAudioBufferSize();
        baseConversionFactor = (double) inputSampleRate / outputSampleRate;
        // The buffer holds audioBufferSize samples, that is half as many stereo frames.
        fifoBuffer = std::make_unique<AudioBuffer>(audioBufferSize / 2);
        temporaryAudioBuffer = std::unique_ptr<int16_t[]>(new int16_t[audioBufferSize]);
        temporaryAudioBufferFrames = audioBufferSize / 2;
    } else {
        LOGE("Failed to open the audio output");
        fifoBuffer = nullptr;
        temporaryAudioBuffer = nullptr;
        temporaryAudioBufferFrames = 0;
    }
}

Audio::AudioLatencySettings Audio::findBestLatencySettings(bool preferLowLatencyAudio) const {
    if (output->lowLatencyRecommended() && preferLowLatencyAudio) {
        return LOW_LATENCY_SETTINGS;
    } else {
        return DEFAULT_LATENCY_SETTINGS;
    }
}

int32_t Audio::computeAudioBufferSize() {
    double maxLatency = computeMaximumLatency();
    LOGI("Average audio latency set to: %f ms", maxLatency * 0.5);
    double sampleRateDivisor = 500.0 / maxLatency;
    return roundToEven(inputSampleRate / sampleRateDivisor);
}

double Audio::computeMaximumLatency() const {
    if (const double wanted = output->bufferMilliseconds(); wanted > 0) return wanted;
    double maxLatency = (audioLatencySettings.bufferSizeInVideoFrames / contentRefreshRate) * 1000;
    return std::max(maxLatency, 32.0);
}

void Audio::start() {
    startRequested = true;
    output->start();
}

void Audio::stop() {
    startRequested = false;
    output->stop();
}

void Audio::write(const int16_t *data, size_t frames) {
    std::lock_guard<std::mutex> lock(writerMutex);
    // No output (it couldn't be opened): the sound is dropped.
    if (fifoBuffer == nullptr) return;
    const double speed = playbackSpeed.load();
    if (speed == 1.0 && !timeStretch.active()) {
        fifoBuffer->write(data, static_cast<int32_t>(frames));
        return;
    }
    stretched.clear();
    if (speed > 1.0) {
        // A device may not reach the speed: the one it has is learned from how full the buffer is, so
        // that more of the sound is kept instead of leaving gaps in it.
        if (speed != stretchedFor) {
            stretchedFor = stretchSpeed = speed;
        }
        // The stretched sound comes in pieces: a part of one counts as already there.
        const double coming = 0.0045 * inputSampleRate;
        const double off = 2.0 * (fifoBuffer->getFramesAvailable() + coming) / fifoBuffer->getCapacityInFrames() - 1.0;
        const double seconds = static_cast<double>(frames) / inputSampleRate / speed;
        stretchSpeed = std::clamp(stretchSpeed * (1.0 + off * seconds), 1.0, speed * 1.05);
        timeStretch.process(data, frames, stretchSpeed * (1.0 + 0.3 * off), stretched);
    } else {
        timeStretch.finish(data, frames, stretched);
        stretchedFor = 1.0;
    }
    if (!stretched.empty()) fifoBuffer->write(stretched.data(), static_cast<int32_t>(stretched.size() / 2));
}

void Audio::setPlaybackSpeed(const double newPlaybackSpeed) {
    playbackSpeed = newPlaybackSpeed;
}

void Audio::setVolume(float newVolume) {
    volume.store(std::clamp(newVolume, 0.0f, 1.0f));
}

void Audio::render(int16_t* outputArray, int32_t numFrames) {
    // The audio thread never waits: while the buffers are being replaced this callback is silent.
    std::unique_lock<std::mutex> lock(buffersMutex, std::try_to_lock);
    if (!lock.owns_lock() || fifoBuffer == nullptr || temporaryAudioBuffer == nullptr) {
        std::fill(outputArray, outputArray + numFrames * 2, 0);
        return;
    }

    double dynamicBufferFactor = computeDynamicBufferConversionFactor(0.001 * numFrames);
    double finalConversionFactor = baseConversionFactor * dynamicBufferFactor;

    // When using low-latency stream, numFrames is very low (~100) and the dynamic buffer scaling doesn't work with rounding.
    // By keeping track of the "fractional" frames we can keep the error smaller.
    framesToSubmit += numFrames * finalConversionFactor;
    int32_t currentFramesToSubmit = std::round(framesToSubmit);
    framesToSubmit -= currentFramesToSubmit;

    // NeoBandit: never more than the buffer holds.
    currentFramesToSubmit = std::clamp(currentFramesToSubmit, 0, temporaryAudioBufferFrames);
    if (currentFramesToSubmit == 0) {
        // Nothing to resample from (the resampler needs at least one frame).
        std::fill(outputArray, outputArray + numFrames * 2, 0);
        return;
    }

    fifoBuffer->read(temporaryAudioBuffer.get(), currentFramesToSubmit);

    resampler.resample(temporaryAudioBuffer.get(), currentFramesToSubmit, outputArray, numFrames);

    float currentVolume = volume.load();
    if (currentVolume < 1.0f) {
        for (int32_t i = 0; i < numFrames * 2; i++) {
            outputArray[i] = static_cast<int16_t>(outputArray[i] * currentVolume);
        }
    }
}

// To prevent audio buffer overruns or underruns we set up a PI controller. The idea is to run the
// audio slower when the buffer is empty and faster when it's full.
double Audio::computeDynamicBufferConversionFactor(double dt) {
    double framesCapacityInBuffer = fifoBuffer->getCapacityInFrames();
    double framesAvailableInBuffer = fifoBuffer->getFramesAvailable();

    // Error is represented by normalized distance to half buffer utilization. Range [-1.0, 1.0]
    double errorMeasure = (framesCapacityInBuffer - 2.0f * framesAvailableInBuffer) / framesCapacityInBuffer;

    // Kept within what the integral term can use, so a long stall (e.g. a pause) doesn't wind it
    // up and skew the speed for a long while after.
    errorIntegral = std::clamp(errorIntegral + errorMeasure * dt, -maxi / ki, maxi / ki);

    // Wikipedia states that human ear resolution is around 3.6 Hz within the octave of 1000–2000 Hz.
    // This changes continuously, so we should try to keep it a very low value.
    double proportionalAdjustment = std::clamp(kp * errorMeasure, -maxp, maxp);

    // Ki is a lot lower, so it's safe if it exceeds the ear threshold. Hopefully convergence will
    // be slow enough to be not perceptible. We need to battle test this value.
    double integralAdjustment = std::clamp(ki * errorIntegral, -maxi, maxi);

    double finalAdjustment = proportionalAdjustment + integralAdjustment;

    LOGD("Audio speed adjustments (p: %f) (i: %f)", proportionalAdjustment, integralAdjustment);

    return 1.0 - (finalAdjustment);
}

int32_t Audio::roundToEven(int32_t x) {
    return (x / 2) * 2;
}

void Audio::onOutputReopened(int32_t sampleRate) {
    LOGI("Audio output reopened at %d Hz", sampleRate);
    configureBuffers(sampleRate);
    if (startRequested) {
        output->start();
    }
}

} //namespace libretrodroid
