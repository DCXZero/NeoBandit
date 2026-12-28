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

#include "timestretch.h"

#include <algorithm>
#include <cmath>

namespace libretrodroid {

namespace {

constexpr size_t CHANNELS = 2;

size_t framesOf(int32_t sampleRate, double milliseconds) {
    return std::max<size_t>(8, static_cast<size_t>(sampleRate * milliseconds / 1000));
}

} // namespace

// Long enough for low notes, short enough for the audio buffer.
TimeStretch::TimeStretch(int32_t sampleRate)
    : overlap(framesOf(sampleRate, 6)), piece(framesOf(sampleRate, 18)), search(framesOf(sampleRate, 12)) { }

void TimeStretch::process(const int16_t* data, size_t frames, double speed, std::vector<int16_t>& output) {
    const size_t skipped = std::min(toSkip, frames);
    toSkip -= skipped;
    input.insert(input.end(), data + skipped * CHANNELS, data + frames * CHANNELS);

    while (input.size() / CHANNELS >= search + piece + overlap) {
        const size_t place = tail.empty() ? 0 : bestPlace();
        const int16_t* start = input.data() + place * CHANNELS;
        const size_t joined = join(start, piece, output);
        output.insert(output.end(), start + joined * CHANNELS, start + piece * CHANNELS);
        tailUsed = 0;
        tail.assign(start + piece * CHANNELS, start + (piece + overlap) * CHANNELS);

        const auto next = static_cast<size_t>(std::llround(static_cast<double>(piece) * std::max(speed, 1.0)));
        const size_t there = std::min(next, input.size() / CHANNELS);
        input.erase(input.begin(), input.begin() + static_cast<ptrdiff_t>(there * CHANNELS));
        toSkip = next - there;
    }
}

void TimeStretch::finish(const int16_t* data, size_t frames, std::vector<int16_t>& output) {
    const size_t joined = join(data, frames, output);
    output.insert(output.end(), data + joined * CHANNELS, data + frames * CHANNELS);
    input.clear();
    toSkip = 0;
}

size_t TimeStretch::join(const int16_t* data, size_t frames, std::vector<int16_t>& output) {
    const size_t joined = std::min(frames, tail.size() / CHANNELS - tailUsed);
    for (size_t i = 0; i < joined * CHANNELS; i++) {
        const size_t place = tailUsed * CHANNELS + i;
        const float in = (static_cast<float>(place / CHANNELS) + 0.5f) / static_cast<float>(overlap);
        output.push_back(static_cast<int16_t>(std::lround(static_cast<float>(tail[place]) * (1 - in) + static_cast<float>(data[i]) * in)));
    }
    tailUsed += joined;
    if (tailUsed * CHANNELS == tail.size()) {
        tail.clear();
        tailUsed = 0;
    }
    return joined;
}

/** First roughly, then around the best one. */
size_t TimeStretch::bestPlace() const {
    constexpr size_t STEP = 4;
    size_t best = 0;
    double most = -1e300;
    const auto look = [&](size_t from, size_t to, size_t by, size_t step) {
        for (size_t place = from; place < to; place += by) {
            if (const double now = likeness(place, step); now > most) {
                most = now;
                best = place;
            }
        }
    };
    look(0, search, STEP, STEP);
    const size_t around = best;
    most = -1e300;
    look(around - std::min(around, STEP - 1), std::min(around + STEP, search), 1, 2);
    return best;
}

double TimeStretch::likeness(size_t place, size_t step) const {
    const int16_t* other = input.data() + place * CHANNELS;
    double same = 0, energy = 1;
    for (size_t i = tailUsed; i < overlap; i += step) {
        // Each side by itself: added together they could cancel out.
        for (size_t at = i * CHANNELS; at < (i + 1) * CHANNELS; at++) {
            const double value = other[at];
            same += tail[at] * value;
            energy += value * value;
        }
    }
    return same / std::sqrt(energy);
}

} // namespace libretrodroid
