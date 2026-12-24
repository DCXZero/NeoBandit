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

#ifndef LIBRETRODROID_TIMESTRETCH_H
#define LIBRETRODROID_TIMESTRETCH_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace libretrodroid {

/**
 * NeoBandit: makes sound shorter without making it higher, for fast-forward. It keeps short pieces of
 * it, each joined to the one before where their waves look the most alike (WSOLA). Stereo, 16 bits.
 */
class TimeStretch {
public:
    explicit TimeStretch(int32_t sampleRate);

    /** Adds [frames] frames to [output], [speed] times shorter; some wait for the next call. */
    void process(const int16_t* data, size_t frames, double speed, std::vector<int16_t>& output);
    /** Back at the normal speed: adds [frames] frames as they are, joined to what came before. */
    void finish(const int16_t* data, size_t frames, std::vector<int16_t>& output);
    bool active() const { return !tail.empty() || !input.empty(); }

private:
    size_t bestPlace() const;
    double likeness(size_t place, size_t step) const;
    /** Goes from the tail to what starts at [data], as far as it gives; returns how many frames that is. */
    size_t join(const int16_t* data, size_t frames, std::vector<int16_t>& output);

    // In frames.
    const size_t overlap, piece, search;
    std::vector<int16_t> input;
    /** What would have followed the last piece. */
    std::vector<int16_t> tail;
    size_t tailUsed = 0;
    /** Of the input still to come. */
    size_t toSkip = 0;
};

} // namespace libretrodroid

#endif //LIBRETRODROID_TIMESTRETCH_H
