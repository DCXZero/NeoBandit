/*
 *     Copyright (C) 2025  Filippo Scognamiglio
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

#include "microphone.h"
#include "oboe/AudioStream.h"
#include "../log.h"
#include "libretro.h"

namespace libretrodroid {

oboe::DataCallbackResult Microphone::onAudioReady(
    oboe::AudioStream* audioStream,
    void* audioData,
    int32_t numFrames
) {
    std::lock_guard<std::mutex> l(lock);
    fifoBuffer->write(audioData, numFrames);
    return oboe::DataCallbackResult::Continue;
}

Microphone::Microphone(int sampleRate):
    mSampleRate(sampleRate),
    fifoBuffer(std::make_unique<oboe::FifoBuffer>(2, sampleRate / 2)) { }

bool Microphone::open() {
    std::lock_guard<std::mutex> l(lock);

    oboe::AudioStreamBuilder builder;
    builder.setDirection(oboe::Direction::Input);
    builder.setInputPreset(oboe::InputPreset::Generic);
    builder.setPerformanceMode(oboe::PerformanceMode::PowerSaving);
    builder.setSharingMode(oboe::SharingMode::Exclusive);
    builder.setSampleRate(mSampleRate);
    builder.setChannelCount(oboe::ChannelCount::Mono);
    builder.setFormat(oboe::AudioFormat::I16);
    builder.setCallback(this);

    oboe::Result result = builder.openStream(inputStream);
    if (result != oboe::Result::OK || inputStream == nullptr) {
        LOGE("Failed to open microphone stream");
        inputStream = nullptr;
        return false;
    }

    // Per the libretro API a microphone starts paused: the core turns it on with set_mic_state.
    return true;
}

bool Microphone::close() {
    // Not under [lock]: stopping waits for the audio callback, which takes [lock] (deadlock).
    std::shared_ptr<oboe::AudioStream> stream = std::move(inputStream);
    mIsRunning = false;
    if (stream == nullptr) return true;
    stream->stop();
    oboe::Result result = stream->close();
    if (result != oboe::Result::OK) {
        LOGE("Failed to close stream");
        return false;
    }
    return true;
}

bool Microphone::setRunning(bool shouldRun) {
    if (inputStream == nullptr) return false;
    oboe::Result result = shouldRun ? inputStream->requestStart() : inputStream->requestStop();
    if (result != oboe::Result::OK) return false;
    mIsRunning = shouldRun;
    return true;
}

bool Microphone::isRunning() const {
    return mIsRunning;
}

int Microphone::read(int16_t* samples, int numSamples) {
    if (!mIsRunning) return -1;
    std::lock_guard<std::mutex> l(lock);
    return fifoBuffer->readNow(samples, numSamples);
}

int Microphone::sampleRate() const {
    return mSampleRate;
}

} // libretrodroid