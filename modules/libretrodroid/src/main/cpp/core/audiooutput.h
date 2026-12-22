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

#ifndef LIBRETRODROID_AUDIOOUTPUT_H
#define LIBRETRODROID_AUDIOOUTPUT_H

#include <cstdint>

namespace libretrodroid {

/** Lemuroid-S: what fills the sound card's buffer (the game's audio, see Audio). */
class AudioSource {
public:
    virtual ~AudioSource() = default;

    /** Fills [output] with [frames] stereo 16-bit frames. Called on the output's own thread. */
    virtual void render(int16_t* output, int32_t frames) = 0;

    /** The output was opened again (e.g. headphones plugged in) at [sampleRate]; 0 if it failed. */
    virtual void onOutputReopened(int32_t sampleRate) = 0;
};

/**
 * Lemuroid-S: a platform's sound output (Oboe on Android). Stereo, 16-bit; it pulls the sound from
 * its AudioSource whenever it needs more.
 */
class AudioOutput {
public:
    virtual ~AudioOutput() = default;

    /** Whether a low-latency stream works well on this device. */
    virtual bool lowLatencyRecommended() const = 0;

    /** How much sound to keep ready, in milliseconds (half of it on average); 0: the engine's default. */
    virtual double bufferMilliseconds() const { return 0; }

    /**
     * Opens the output. [framesPerCallback] is a hint (0: the system's choice). Returns the output's
     * sample rate, or 0 if it couldn't be opened (the game then plays silently).
     */
    virtual int32_t open(AudioSource* source, bool lowLatency, int32_t framesPerCallback) = 0;

    virtual void start() = 0;
    virtual void stop() = 0;
};

} // namespace libretrodroid

#endif //LIBRETRODROID_AUDIOOUTPUT_H
