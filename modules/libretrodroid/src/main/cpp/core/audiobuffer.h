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

#ifndef LIBRETRODROID_AUDIOBUFFER_H
#define LIBRETRODROID_AUDIOBUFFER_H

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <memory>

namespace libretrodroid {

/**
 * Lemuroid-S: a ring buffer of stereo 16-bit frames between one writer (the emulation thread) and
 * one reader (the audio thread), without locks. Replaces Oboe's FifoBuffer so core/ doesn't need
 * Oboe; same behaviour: writes that don't fit are dropped, reads short of frames are filled with
 * silence.
 */
class AudioBuffer {
public:
    explicit AudioBuffer(int32_t capacityInFrames)
        : capacity(std::max(capacityInFrames, 1)),
          samples(new int16_t[static_cast<size_t>(capacity) * CHANNELS]) { }

    int32_t getCapacityInFrames() const { return capacity; }

    int32_t getFramesAvailable() const {
        return static_cast<int32_t>(writeCount.load(std::memory_order_acquire) - readCount.load(std::memory_order_acquire));
    }

    /** Writes up to [frames] frames; returns how many fit. Writer thread only. */
    int32_t write(const int16_t* data, int32_t frames) {
        const uint64_t written = writeCount.load(std::memory_order_relaxed);
        const uint64_t read = readCount.load(std::memory_order_acquire);
        const int32_t free = capacity - static_cast<int32_t>(written - read);
        const int32_t count = std::clamp(frames, 0, free);
        copy(data, static_cast<int32_t>(written % capacity), count, true);
        writeCount.store(written + count, std::memory_order_release);
        return count;
    }

    /** Reads up to [frames] frames, filling the rest with silence; returns how many were read. Reader thread only. */
    int32_t read(int16_t* output, int32_t frames) {
        const uint64_t read = readCount.load(std::memory_order_relaxed);
        const uint64_t written = writeCount.load(std::memory_order_acquire);
        const int32_t count = std::clamp(frames, 0, static_cast<int32_t>(written - read));
        copy(output, static_cast<int32_t>(read % capacity), count, false);
        if (count < frames) {
            std::memset(output + static_cast<size_t>(count) * CHANNELS, 0, static_cast<size_t>(frames - count) * CHANNELS * sizeof(int16_t));
        }
        readCount.store(read + count, std::memory_order_release);
        return count;
    }

private:
    static constexpr int32_t CHANNELS = 2;

    // Copies [count] frames into (or out of) the ring starting at its frame [start], wrapping at its end.
    void copy(const int16_t* outside, int32_t start, int32_t count, bool intoRing) {
        const int32_t first = std::min(count, capacity - start);
        const size_t frameBytes = CHANNELS * sizeof(int16_t);
        int16_t* ring = samples.get();
        if (intoRing) {
            std::memcpy(ring + static_cast<size_t>(start) * CHANNELS, outside, first * frameBytes);
            std::memcpy(ring, outside + static_cast<size_t>(first) * CHANNELS, (count - first) * frameBytes);
        } else {
            auto* to = const_cast<int16_t*>(outside);
            std::memcpy(to, ring + static_cast<size_t>(start) * CHANNELS, first * frameBytes);
            std::memcpy(to + static_cast<size_t>(first) * CHANNELS, ring, (count - first) * frameBytes);
        }
    }

    const int32_t capacity;
    std::unique_ptr<int16_t[]> samples;
    std::atomic<uint64_t> writeCount { 0 };
    std::atomic<uint64_t> readCount { 0 };
};

} // namespace libretrodroid

#endif //LIBRETRODROID_AUDIOBUFFER_H
