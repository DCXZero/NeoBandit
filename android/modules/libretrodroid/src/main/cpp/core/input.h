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

#ifndef LIBRETRODROID_INPUT_H
#define LIBRETRODROID_INPUT_H

#include <cstdint>
#include <unordered_set>
#include <array>
#include <mutex>

namespace libretrodroid {

class Input {

private:
    struct GamePadState {
        std::unordered_set<int> pressedKeys;

        int dpadXAxis = 0;
        int dpadYAxis = 0;
        float joypadLeftXAxis = 0;
        float joypadLeftYAxis = 0;
        float joypadRightXAxis = 0;
        float joypadRightYAxis = 0;
        float pointerScreenXAxis = -1;
        float pointerScreenYAxis = -1;
    };

public:
    static constexpr int MOTION_SOURCE_DPAD = 0;
    static constexpr int MOTION_SOURCE_ANALOG_LEFT = 1;
    static constexpr int MOTION_SOURCE_ANALOG_RIGHT = 2;
    static constexpr int MOTION_SOURCE_POINTER = 3;
    static constexpr int MAX_RANGE_MOTION = 0x7fff;

    static constexpr int RETRO_DEVICE_ID_JOYPAD_UP_LEFT = 50;
    static constexpr int RETRO_DEVICE_ID_JOYPAD_UP_RIGHT = 51;
    static constexpr int RETRO_DEVICE_ID_JOYPAD_DOWN_LEFT = 52;
    static constexpr int RETRO_DEVICE_ID_JOYPAD_DOWN_RIGHT = 53;

    int16_t getInputState(unsigned port, unsigned device, unsigned index, unsigned id);

    /**
     * NeoBandit: melonDS DS has the microphone on L3 and opens and closes the console with L2 + Y.
     * In the app they're L2 and L3.
     */
    void setMelonDsButtons(bool on) { melonDsButtons = on; }

    /** [retroId]: a RETRO_DEVICE_ID_JOYPAD_* id, or one of the diagonal ids above. */
    void onButton(unsigned int port, int retroId, bool pressed);
    void onMotionEvent(int port, int motionSource, float xAxis, float yAxis);

    /**
     * NeoBandit: everything the touch controls hold right now, on the first port, on top of what a
     * gamepad holds there. [buttons]: one bit per RETRO_DEVICE_ID_JOYPAD_*; sticks: -1..1, y down.
     * Any thread. A tap the core had no time to see still counts (see [startRun]).
     */
    void setTouchPad(uint32_t buttons, float leftX, float leftY, float rightX, float rightY);

    /**
     * Before every retro_run: takes in what the touch controls did since the last one. A new press
     * stays visible for two runs even when it's let go sooner: a quick tap can begin and end
     * between two frames, and many games only read the buttons every other frame. A button pressed
     * again before the core saw it let go is shown released for one run first: two taps stay two.
     */
    void startRun();
    /** When the core asks for fresh input: takes in what was pressed since the run started. */
    void poll();
    /**
     * Releases every key and centers every axis of the gamepads. What the touch controls hold stays:
     * they say themselves when they let go, and only tell changes.
     */
    void reset();
    /** Forgets everything, for a new game. */
    void clear();

private:
    int16_t stateOf(unsigned port, unsigned device, unsigned index, unsigned id);

    template<typename ...T>
    bool anyPressed(unsigned int port, unsigned int id, T&... args) const;
    bool anyPressed(unsigned int port, unsigned int id) const;

    static constexpr int MAX_PORTS = 4;
    bool melonDsButtons = false;
    GamePadState pads[MAX_PORTS];

    struct Stick {
        float x = 0, y = 0;
        bool pushed() const { return x != 0 || y != 0; }
    };

    /** The touch controls and the touchscreen. Bits after the buttons' stand for what else is held. */
    struct TouchState {
        static constexpr uint32_t LEFT_STICK = 1u << 16;
        static constexpr uint32_t RIGHT_STICK = 1u << 17;
        static constexpr uint32_t POINTER = 1u << 18;

        /** Held now. */
        uint32_t live = 0;
        /** Newly pressed since the core last looked; seen by the current run; seen by the one before. */
        uint32_t pending = 0, current = 0, previous = 0;
        /** Pressed again too soon: shown released during this run. */
        uint32_t gap = 0;
        /** What the core sees until it looks again. */
        uint32_t visible = 0;
        /** Where each stick and the pointer are, or were last when let go. */
        Stick left, right, pointer;
        Stick visibleLeft, visibleRight, visiblePointer;
    };
    TouchState touch;

    static constexpr uint32_t TOUCH_TAPS = 0xFFFF | TouchState::POINTER;
    void setTouchHeld(uint32_t held, uint32_t of);
    void showTouch();
    // Events come from the UI thread while the core reads the state on the GL thread.
    std::mutex lock;
};

}

#endif //LIBRETRODROID_INPUT_H
