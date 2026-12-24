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

#ifndef LIBRETRODROID_FPSSYNC_H
#define LIBRETRODROID_FPSSYNC_H

#include <chrono>
#include <thread>

namespace libretrodroid {

typedef std::chrono::steady_clock::time_point TimePoint;
typedef std::chrono::duration<long, std::micro> Duration;

class FPSSync {
public:
    // NeoBandit: framesPerPicture > 1 shows one picture every that many content frames (30 fps
    // mode), paced by the clock; the content itself keeps running at its normal speed.
    FPSSync(double contentRefreshRate, double screenRefreshRate, unsigned framesPerPicture = 1);
    ~FPSSync() { }

    void reset();
    unsigned advanceFrames();
    /** When the next frame is due; in the past if nothing sets the pace here. */
    TimePoint due() const { return useVSync ? MIN_TIME : lastFrame; }
    double getTimeStretchFactor();
private:

    double screenRefreshRate;
    double contentRefreshRate;
    bool useVSync;
    unsigned framesPerPicture = 1;
    const double FPS_TOLERANCE = 5;

    const TimePoint MIN_TIME = TimePoint::min();
    void start();

    TimePoint lastFrame = MIN_TIME;
    Duration sampleInterval {};
};

}


#endif //LIBRETRODROID_FPSSYNC_H
