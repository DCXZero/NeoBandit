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

#include "oboeaudiooutput.h"

#include "../core/log.h"

namespace libretrodroid {

OboeAudioOutput::~OboeAudioOutput() {
    if (stream != nullptr) stream->close();
}

bool OboeAudioOutput::lowLatencyRecommended() const {
    return oboe::AudioStreamBuilder::isAAudioRecommended();
}

int32_t OboeAudioOutput::open(AudioSource* newSource, bool newLowLatency, int32_t newFramesPerCallback) {
    source = newSource;
    lowLatency = newLowLatency;
    framesPerCallback = newFramesPerCallback;
    return openStream();
}

int32_t OboeAudioOutput::openStream() {
    std::lock_guard<std::mutex> lock(streamLock);
    oboe::AudioStreamBuilder builder;
    builder.setChannelCount(2);
    builder.setDirection(oboe::Direction::Output);
    builder.setFormat(oboe::AudioFormat::I16);
    builder.setDataCallback(this);
    builder.setErrorCallback(this);

    if (lowLatency) {
        builder.setPerformanceMode(oboe::PerformanceMode::LowLatency);
    } else if (framesPerCallback > 0) {
        builder.setFramesPerCallback(framesPerCallback);
    }

    oboe::Result result = builder.openManagedStream(stream);
    if (result != oboe::Result::OK) {
        LOGE("Failed to create stream. Error: %s", oboe::convertToText(result));
        stream = nullptr;
        latencyTuner = nullptr;
        return 0;
    }
    latencyTuner = std::make_unique<oboe::LatencyTuner>(*stream);
    return stream->getSampleRate();
}

void OboeAudioOutput::start() {
    std::lock_guard<std::mutex> lock(streamLock);
    if (stream != nullptr) stream->requestStart();
}

void OboeAudioOutput::stop() {
    std::lock_guard<std::mutex> lock(streamLock);
    if (stream != nullptr) stream->requestStop();
}

oboe::DataCallbackResult OboeAudioOutput::onAudioReady(oboe::AudioStream*, void* audioData, int32_t numFrames) {
    source->render(reinterpret_cast<int16_t*>(audioData), numFrames);
    if (latencyTuner != nullptr) latencyTuner->tune();
    return oboe::DataCallbackResult::Continue;
}

void OboeAudioOutput::onErrorAfterClose(oboe::AudioStream* oldStream, oboe::Result result) {
    AudioStreamErrorCallback::onErrorAfterClose(oldStream, result);
    LOGI("Stream error in oboe::onErrorAfterClose %s", oboe::convertToText(result));

    // A device change (e.g. Bluetooth headphones): a new stream on the new device.
    if (result != oboe::Result::ErrorDisconnected)
        return;

    int32_t sampleRate = openStream();
    // The source restarts the output if it was playing.
    source->onOutputReopened(sampleRate);
}

} // namespace libretrodroid
